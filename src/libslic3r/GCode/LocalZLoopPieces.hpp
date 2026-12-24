#ifndef slic3r_LocalZLoopPieces_hpp_
#define slic3r_LocalZLoopPieces_hpp_

// Trolli Slicer: what is left of a wall loop after it was cut at the borders of painted colours. Every end of a piece is a stop
// of the nozzle on the visible wall, so pieces that touch are joined again: the loop was opened at an arbitrary point before.

#include "../ExtrusionEntity.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace Slic3r {
namespace LocalZLoopPieces {

// Clipping moves points by up to one unit in each direction.
inline bool same_place(const Point &a, const Point &b) { return (a - b).cast<double>().squaredNorm() <= 8.; }

inline bool same_line(const ExtrusionPath &a, const ExtrusionPath &b)
{
    return a.role() == b.role() && a.inset_idx == b.inset_idx && a.is_force_no_extrusion() == b.is_force_no_extrusion() &&
           std::abs(a.width - b.width) < 1e-4f && std::abs(a.height - b.height) < 1e-4f && std::abs(a.mm3_per_mm - b.mm3_per_mm) < 1e-6;
}

inline double length_of(const ExtrusionPaths &paths)
{
    double length = 0.;
    for (const ExtrusionPath &path : paths)
        length += path.length();
    return length;
}

// Nothing was cut away: `clipped` is all of a loop of this length. Losing less than 0.01 mm at a border does not count.
inline bool is_complete(double loop_length, const ExtrusionPaths &clipped) { return length_of(clipped) >= loop_length - scale_(0.01); }

// Every entry of the result prints without a stop, `next` begins where the path before it ends. The clipper keeps neither the
// order nor the direction of its lines, only their ends can tell what belongs together.
inline std::vector<ExtrusionPaths> join(ExtrusionPaths &&pieces)
{
    std::vector<ExtrusionPaths> runs;
    runs.reserve(pieces.size());
    for (ExtrusionPath &piece : pieces)
        if (piece.polyline.points.size() >= 2) {
            runs.emplace_back();
            runs.back().emplace_back(std::move(piece));
        }

    const auto can_reverse = [](const ExtrusionPaths &run) {
        return std::all_of(run.begin(), run.end(), [](const ExtrusionPath &path) { return path.can_reverse(); });
    };
    const auto reverse = [](ExtrusionPaths &run) {
        for (ExtrusionPath &path : run)
            path.reverse();
        std::reverse(run.begin(), run.end());
    };
    // Puts `b` behind `a`, which end and begin at the same place.
    const auto append_run = [](ExtrusionPaths &a, ExtrusionPaths &&b) {
        size_t first = 0;
        if (same_line(a.back(), b.front())) {
            // the arcs fitted to the two halves do not fit to the whole
            a.back().polyline.fitting_result.clear();
            Points       &to   = a.back().polyline.points;
            const Points &from = b.front().polyline.points;
            to.insert(to.end(), from.begin() + 1, from.end());
            first = 1;
        } else {
            b.front().polyline.points.front() = a.back().polyline.points.back(); // else the nozzle would travel by one unit
        }
        a.insert(a.end(), std::make_move_iterator(b.begin() + first), std::make_move_iterator(b.end()));
    };

    for (size_t i = 0; i < runs.size(); ++i)
        for (size_t j = i + 1; j < runs.size();) {
            ExtrusionPaths &a = runs[i], &b = runs[j];
            const Point a0 = a.front().first_point(), a1 = a.back().last_point(), b0 = b.front().first_point(), b1 = b.back().last_point();
            bool joined = true;
            if (same_place(a1, b0)) {
                append_run(a, std::move(b));
            } else if (same_place(b1, a0)) {
                append_run(b, std::move(a));
                a = std::move(b);
            } else if (same_place(a1, b1) && can_reverse(b)) {
                reverse(b);
                append_run(a, std::move(b));
            } else if (same_place(a0, b0) && can_reverse(a)) {
                reverse(a);
                append_run(a, std::move(b));
            } else {
                joined = false;
            }
            if (joined) {
                runs.erase(runs.begin() + j);
                j = i + 1; // the longer run may touch one that did not fit before
            } else {
                ++j;
            }
        }
    return runs;
}

// Shortest travels from `start` on, each run in the direction that is nearer.
inline void order(std::vector<ExtrusionPaths> &runs, const Point &start)
{
    Point current = start;
    for (size_t i = 0; i < runs.size(); ++i) {
        size_t best          = i;
        bool   best_reversed = false;
        double best_distance = std::numeric_limits<double>::max();
        for (size_t j = i; j < runs.size(); ++j) {
            const double to_first = (runs[j].front().first_point() - current).cast<double>().squaredNorm();
            if (to_first < best_distance) {
                best_distance = to_first;
                best          = j;
                best_reversed = false;
            }
            const double to_last = (runs[j].back().last_point() - current).cast<double>().squaredNorm();
            if (to_last < best_distance &&
                std::all_of(runs[j].begin(), runs[j].end(), [](const ExtrusionPath &path) { return path.can_reverse(); })) {
                best_distance = to_last;
                best          = j;
                best_reversed = true;
            }
        }
        std::swap(runs[i], runs[best]);
        if (best_reversed) {
            for (ExtrusionPath &path : runs[i])
                path.reverse();
            std::reverse(runs[i].begin(), runs[i].end());
        }
        current = runs[i].back().last_point();
    }
}

} // namespace LocalZLoopPieces
} // namespace Slic3r

#endif // slic3r_LocalZLoopPieces_hpp_
