#ifndef slic3r_LocalZLoopPieces_hpp_
#define slic3r_LocalZLoopPieces_hpp_

// Trolli Slicer: what is left of a wall loop after it was cut at the borders of painted colours. Every end of a piece is a stop
// of the nozzle on the visible wall, so pieces that touch are joined again: the loop was opened at an arbitrary point before.

#include "../ExtrusionEntity.hpp"
#include "../Line.hpp"

#include <algorithm>
#include <array>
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

// ---- Ends on the inner wall ----
//
// Where the colour of a wall changes, the line has to stop, and every stop leaves a small bulge. Behind the outer wall nobody
// sees it. So the outer wall takes over the last millimetres of the wall next to it: the nozzle begins on the inner wall, moves
// out at the border while it prints, and goes back in at the other end. No plastic is added, the inner wall gives what the way
// across needs. The wipe goes back over the end of the line, so it is on the inner wall as well.

struct Run
{
    ExtrusionPaths paths;
    int            wall        = -1;    // 0 is the outer wall
    size_t         position    = 0;     // place in the print order, for the caller
    bool           ends_inside = false; // out: begins or ends on the wall next to it
    bool           joined      = false; // out: an outer wall goes on where this one ends
};

constexpr double INSIDE_LENGTH     = 3.;  // mm on the inner wall, more than a usual wipe
constexpr double INSIDE_MIN_LENGTH = 0.8; // mm, below that only one end of the outer wall goes inside
constexpr double INSIDE_SHORTEST   = 0.15; // mm, not worth it below
constexpr double INSIDE_MIN_REST   = 2.;  // mm, a shorter rest of the inner wall is taken along
constexpr double BORDER_DISTANCE   = 0.2; // line widths between the border and the corner of the outer wall
constexpr double CROSSING_SHIFT    = 1.05; // line widths along the wall on the way across, at a border square to the wall

// Cuts `distance` (scaled) off the front of a run and returns it. The run has to be longer.
inline ExtrusionPaths take_front(ExtrusionPaths &run, double distance)
{
    ExtrusionPaths front;
    while (!run.empty() && distance > 0.) {
        const double length = run.front().length();
        if (length <= distance + 1. && run.size() > 1) {
            distance -= length;
            front.emplace_back(std::move(run.front()));
            run.erase(run.begin());
            continue;
        }
        ExtrusionPath &path = run.front();
        path.polyline.fitting_result.clear();
        Points &points = path.polyline.points;
        Points  head{points.front()};
        bool    rest = false;
        for (size_t i = 1; i < points.size(); ++i) {
            const Vec2d  step = (points[i] - points[i - 1]).cast<double>();
            const double l    = step.norm();
            if (l > distance) {
                const Point cut = points[i - 1] + Point((step * (distance / l)).cast<coord_t>());
                if (cut != head.back())
                    head.emplace_back(cut);
                points.erase(points.begin(), points.begin() + i);
                if (points.front() != cut)
                    points.insert(points.begin(), cut);
                rest = points.size() >= 2;
                break;
            }
            distance -= l;
            head.emplace_back(points[i]);
        }
        if (head.size() >= 2) {
            Polyline line;
            line.points = std::move(head);
            front.emplace_back(std::move(line), path);
        }
        if (!rest)
            run.erase(run.begin());
        break;
    }
    return front;
}

inline void reverse_run(ExtrusionPaths &run)
{
    for (ExtrusionPath &path : run)
        path.reverse();
    std::reverse(run.begin(), run.end());
}

// The point `distance` (scaled) behind the front of the run, or its end.
inline Point point_at(const ExtrusionPaths &run, double distance)
{
    for (const ExtrusionPath &path : run)
        for (size_t i = 1; i < path.polyline.points.size(); ++i) {
            const Vec2d  step = (path.polyline.points[i] - path.polyline.points[i - 1]).cast<double>();
            const double l    = step.norm();
            if (l >= distance && l > 0.)
                return path.polyline.points[i - 1] + Point((step * (distance / l)).cast<coord_t>());
            distance -= l;
        }
    return run.back().last_point();
}

// `grip`, `min_grip` (mm): the runs are bridges over open air with that much wall on solid ground at both ends, and this much of it
// has to stay. 0: no bridges.
inline void end_inside(std::vector<Run> &runs, double grip = 0., double min_grip = 0.)
{
    struct End
    {
        size_t run      = size_t(-1);
        bool   back     = false;
        double cut_away = 0.; // scaled, what the inner wall leaves out at the border
        double hook     = 0.; // scaled, what the outer wall takes over
        bool   valid() const { return run != size_t(-1); }
    };
    std::vector<double> length(runs.size());
    std::vector<bool>   reversible(runs.size()), used_front(runs.size(), false), used_back(runs.size(), false);
    // both walls as if they began at the border: [front, back]
    std::vector<std::array<Point, 2>> tip(runs.size());
    std::vector<std::array<Vec2d, 2>> direction(runs.size());
    for (size_t i = 0; i < runs.size(); ++i) {
        ExtrusionPaths &run = runs[i].paths;
        length[i]           = length_of(run);
        if (length[i] <= 0. || std::any_of(run.begin(), run.end(), [](const ExtrusionPath &path) { return path.polyline.points.size() < 2; }))
            continue; // stays as it is: reversible is false
        reversible[i] = std::all_of(run.begin(), run.end(), [](const ExtrusionPath &path) { return path.can_reverse() && !path.is_force_no_extrusion(); });
        const double look = std::min(scale_(1.), length[i]);
        tip[i]       = {run.front().first_point(), run.back().last_point()};
        direction[i] = {(point_at(run, look) - tip[i][0]).cast<double>().normalized(),
                        (point_at(run, length[i] - look) - tip[i][1]).cast<double>().normalized()};
    }

    std::vector<std::array<End, 2>> ends(runs.size());
    for (size_t i = 0; i < runs.size(); ++i) {
        if (runs[i].wall != 0 || !reversible[i])
            continue;
        const double width = scale_(std::max(runs[i].paths.front().width, runs[i].paths.back().width));
        if (width <= 0. || length[i] < 4. * BORDER_DISTANCE * width)
            continue;
        for (int side = 0; side < 2; ++side) {
            End    best;
            double best_distance = std::numeric_limits<double>::max();
            for (size_t j = 0; j < runs.size(); ++j) {
                if (runs[j].wall != 1 || !reversible[j])
                    continue;
                for (int other = 0; other < 2; ++other) {
                    if (other == 0 ? used_front[j] : used_back[j])
                        continue;
                    const Vec2d  way    = (tip[j][other] - tip[i][side]).cast<double>();
                    const Vec2d &along  = direction[i][side];
                    const double ahead  = way.dot(along);
                    const double beside = std::abs(way.x() * along.y() - way.y() * along.x());
                    // side by side, leading away from the border in the same direction
                    if (beside < 0.5 * width || beside > 1.6 * width || std::abs(ahead) > 2.5 * width || along.dot(direction[j][other]) < 0.8 ||
                        way.norm() >= best_distance)
                        continue;
                    // the next stripe of the same colour is not beside this one
                    if (ahead >= length[i] || ahead + length[j] <= 0.)
                        continue;
                    best_distance = way.norm();
                    best.run      = j;
                    best.back     = other == 1;
                    // The way across has to hold what is left out: corner + cut_away = its length. With a slanted border the
                    // inner wall reaches further (ahead < 0) or less far than the outer one.
                    const double corner = BORDER_DISTANCE * width;
                    best.cut_away = ahead <= 0. ? (beside * beside + ahead * ahead - 2. * ahead * corner) / (4. * corner - 2. * ahead) :
                                                  std::max(0., (BORDER_DISTANCE + CROSSING_SHIFT) * width - ahead);
                }
            }
            if (best.valid()) {
                (best.back ? used_back : used_front)[best.run] = true;
                ends[i][side] = best;
            }
        }
    }

    // How much every inner run can give.
    for (size_t j = 0; j < runs.size(); ++j) {
        std::vector<End*> users;
        double            left = length[j];
        for (std::array<End, 2> &pair : ends)
            for (End &end : pair)
                if (end.valid() && end.run == j) {
                    users.emplace_back(&end);
                    left -= end.cut_away;
                }
        if (users.empty())
            continue;
        if (left < scale_(INSIDE_MIN_LENGTH) * double(users.size())) {
            // Too short for all ends. One is better than none: the whole inner wall, then the outer one, without a stop between them.
            for (size_t k = 1; k < users.size(); ++k)
                *users[k] = End();
            End &end     = *users.front();
            end.cut_away = std::min(end.cut_away, 0.5 * length[j]);
            end.hook     = length[j] - end.cut_away;
            if (end.hook < scale_(INSIDE_SHORTEST))
                end = End();
            continue;
        }
        double hook = std::min(scale_(INSIDE_LENGTH), left / double(users.size()));
        if (left - hook * double(users.size()) < scale_(INSIDE_MIN_REST))
            hook = left / double(users.size());
        for (End *end : users)
            end->hook = hook;
        if (grip <= 0.)
            continue;
        // Nothing may begin or end over the air: what is left of the inner wall and the outer wall both start where the hook ends.
        for (End *end : users) {
            const ExtrusionPaths &run    = runs[j].paths;
            double                ground = 0.; // from this end on
            for (size_t k = 0; k < run.size(); ++k) {
                const ExtrusionPath &path = end->back ? run[run.size() - 1 - k] : run[k];
                if (path.role() == erOverhangPerimeter)
                    break;
                ground += path.length();
            }
            end->hook = std::min(end->hook, std::min(ground, scale_(grip)) - scale_(min_grip) - end->cut_away);
            if (end->hook < scale_(INSIDE_SHORTEST))
                *end = End();
        }
    }

    for (size_t i = 0; i < runs.size(); ++i)
        for (int side = 0; side < 2; ++side) {
            const End end = ends[i][side];
            if (!end.valid())
                continue;
            ExtrusionPaths &outer = runs[i].paths, &inner = runs[end.run].paths;
            if (outer.empty() || inner.empty())
                continue;
            // both from the border on
            if (side == 1)
                reverse_run(outer);
            if (end.back)
                reverse_run(inner);
            const double width    = scale_(outer.front().width);
            const double corner   = BORDER_DISTANCE * width;
            const double cut_away = end.cut_away;
            const double mm3_out  = outer.front().mm3_per_mm, mm3_in = inner.front().mm3_per_mm;
            take_front(outer, corner);
            if (cut_away > 0.)
                take_front(inner, cut_away);
            // the last user takes all there is, the calculated length may miss a few units
            const bool     all  = length_of(inner) - end.hook < scale_(0.05);
            ExtrusionPaths hook = all ? std::move(inner) : take_front(inner, end.hook);
            if (all)
                inner.clear();
            if (!inner.empty() && end.back)
                reverse_run(inner);
            if (!hook.empty() && !outer.empty()) {
                reverse_run(hook); // towards the border
                ExtrusionPath across(Polyline(hook.back().last_point(), outer.front().first_point()), outer.front());
                across.inset_idx = hook.back().inset_idx;
                const double way = across.length();
                if (way > 1.) {
                    // as much plastic as the two ends leave out
                    across.mm3_per_mm = mm3_out * std::clamp((corner * mm3_out + cut_away * mm3_in) / (way * mm3_out), 0.1, 1.2);
                    hook.emplace_back(std::move(across));
                }
                outer.insert(outer.begin(), std::make_move_iterator(hook.begin()), std::make_move_iterator(hook.end()));
                runs[i].ends_inside = true;
            }
            if (side == 1)
                reverse_run(outer);
        }
    runs.erase(std::remove_if(runs.begin(), runs.end(), [](const Run &run) { return run.paths.empty(); }), runs.end());
}

// Does any part of `a` lie within `distance` (scaled) of `b`? Lines that do not cross are nearest at a point of one of them.
inline bool beside(const ExtrusionPaths &a, const ExtrusionPaths &b, double distance)
{
    const double limit   = distance * distance;
    const auto   near_to = [limit](const ExtrusionPaths &points, const ExtrusionPaths &lines) {
        for (const ExtrusionPath &p : points)
            for (const Point &point : p.polyline.points)
                for (const ExtrusionPath &l : lines)
                    for (size_t i = 1; i < l.polyline.points.size(); ++i)
                        if (Line::distance_to_squared(point, l.polyline.points[i - 1], l.polyline.points[i]) < limit)
                            return true;
        return false;
    };
    return near_to(a, b) || near_to(b, a);
}

// After end_inside() the outer wall begins on the inner one, where the rest of that ends. Print this rest directly before it and
// towards it, then the nozzle goes on without a stop or a way in between. The outer wall keeps its direction and the inner wall
// next to it still comes first. Returns the number of joints.
inline size_t join_inner_rests(std::vector<Run> &runs)
{
    size_t joints = 0;
    for (size_t k = 1; k < runs.size(); ++k) {
        if (runs[k].wall != 0 || !runs[k].ends_inside)
            continue;
        const Point start = runs[k].paths.front().first_point();
        // the same position: no whole loop prints between them
        for (size_t j = k; j-- > 0 && runs[j].position == runs[k].position;) {
            Run &inner = runs[j];
            if (inner.wall != 1 || inner.joined)
                continue;
            const bool at_back = same_place(inner.paths.back().last_point(), start);
            if (!at_back && !(same_place(inner.paths.front().first_point(), start) &&
                              std::all_of(inner.paths.begin(), inner.paths.end(), [](const ExtrusionPath &path) { return path.can_reverse(); })))
                continue;
            // an outer wall in between that lies beside this inner one needs it first
            const double distance = 1.7 * scale_(double(runs[k].paths.front().width));
            bool         blocked  = false;
            for (size_t m = j + 1; m < k && !blocked; ++m)
                blocked = runs[m].wall == 0 && beside(inner.paths, runs[m].paths, distance);
            if (!blocked) {
                if (!at_back)
                    reverse_run(inner.paths);
                inner.joined = true;
                const Point end = inner.paths.back().last_point();
                if (end != start) { // else the nozzle would travel by one unit
                    runs[k].paths.front().polyline.fitting_result.clear();
                    runs[k].paths.front().polyline.points.front() = end;
                }
                std::rotate(runs.begin() + j, runs.begin() + j + 1, runs.begin() + k);
                ++joints;
            }
            break;
        }
    }
    return joints;
}

} // namespace LocalZLoopPieces
} // namespace Slic3r

#endif // slic3r_LocalZLoopPieces_hpp_
