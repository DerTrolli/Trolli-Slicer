#ifndef slic3r_WallBridges_hpp_
#define slic3r_WallBridges_hpp_

// Trolli Slicer: finds the walls of a layer that bridge open air. Such a line only holds if it goes from solid ground to solid
// ground in one go: one filament, one pass of full layer height. The gradients keep these places whole, see add_gradient_passes().

#include "BoundingBox.hpp"
#include "ClipperUtils.hpp"
#include "ExPolygon.hpp"
#include "Polygon.hpp"
#include "Polyline.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace Slic3r {
namespace WallBridges {

constexpr double GRIP         = 3.;   // mm of wall on solid ground at both ends of a bridge
constexpr double MIN_GRIP     = 1.5;  // mm, what is left of it where the outer wall ends on the inner one
constexpr double MIN_LENGTH   = 0.8;  // mm of air, a line gets over less than that anyway
constexpr double MIN_GROUND   = 1.5;  // mm, a shorter wall between two bridges belongs to them
constexpr double STRAIGHT     = 0.8;  // distance of the ends / length of the line
constexpr double END_SLOPE    = 0.5;  // cosine of the angle between the line at its ends and the straight way across
constexpr double CURVED       = 0.4;  // the same for a curved line right beside a bridge: the notch at the top of an arch
constexpr double BESIDE_GROUND = 1.;  // line widths from the ground to the middle of a line; a nearer one is a steep overhang: it is held
                                      // by the wall beside it

struct Walls
{
    double outer_width = 0.; // mm
    double spacing     = 0.; // mm, from wall to wall
    int    count       = 0;
};

// Positions along a closed line, scaled. `to` may lie beyond the end of the line, it goes on at the start then.
struct Span
{
    double from = 0.;
    double to   = 0.;
};

class Loop
{
public:
    explicit Loop(const Polygon &polygon) : m_points(polygon.points)
    {
        m_points.emplace_back(m_points.front());
        m_at.reserve(m_points.size());
        m_at.emplace_back(0.);
        for (size_t i = 1; i < m_points.size(); ++i)
            m_at.emplace_back(m_at.back() + (m_points[i] - m_points[i - 1]).cast<double>().norm());
    }

    double          length() const { return m_at.back(); }
    const Points   &points() const { return m_points; }

    double wrap(double position) const
    {
        const double rest = std::fmod(position, this->length());
        return rest < 0. ? rest + this->length() : rest;
    }

    Point at(double position) const
    {
        position       = this->wrap(position);
        const size_t i = std::clamp<size_t>(std::upper_bound(m_at.begin(), m_at.end(), position) - m_at.begin(), 1, m_points.size() - 1);
        const double l = m_at[i] - m_at[i - 1];
        return l <= 0. ? m_points[i] : Point(m_points[i - 1] + Point(((m_points[i] - m_points[i - 1]).cast<double>() * ((position - m_at[i - 1]) / l)).cast<coord_t>()));
    }

    // of a point on the line
    double position_of(const Point &point) const
    {
        double best = std::numeric_limits<double>::max(), position = 0.;
        for (size_t i = 1; i < m_points.size(); ++i) {
            const Vec2d  a = m_points[i - 1].cast<double>(), step = m_points[i].cast<double>() - a, way = point.cast<double>() - a;
            const double l = m_at[i] - m_at[i - 1];
            if (l <= 0.)
                continue;
            const double t        = std::clamp(way.dot(step) / (l * l), 0., 1.);
            const double distance = (way - t * step).squaredNorm();
            if (distance < best) {
                best     = distance;
                position = m_at[i - 1] + t * l;
            }
        }
        return position;
    }

    // The line from one position to the other, once around at most.
    Polyline cut(const Span &span) const
    {
        Polyline out;
        out.points.emplace_back(this->at(span.from));
        const double start = this->wrap(span.from), end = start + std::min(span.to - span.from, this->length());
        for (int round = 0; round < 2; ++round)
            for (size_t i = 0; i + 1 < m_points.size(); ++i)
                if (const double position = m_at[i] + round * this->length(); position > start && position < end && m_points[i] != out.points.back())
                    out.points.emplace_back(m_points[i]);
        if (const Point last = this->at(end); last != out.points.back())
            out.points.emplace_back(last);
        return out;
    }

private:
    Points              m_points; // the first one again at the end
    std::vector<double> m_at;
};

// Where a loop is not above `ground`, in the order of the loop. The place where the loop starts does not cut a piece in two.
inline std::vector<Span> air_of(const Loop &loop, const Polygons &ground)
{
    const double      length = loop.length(), tiny = 10.;
    std::vector<Span> spans;
    for (const Polyline &piece : diff_pl(Polyline(loop.points()), ground)) {
        if (piece.points.size() < 2)
            continue;
        const double l = piece.length();
        if (l <= tiny)
            continue;
        if (l >= length - tiny)
            return {{0., length}};
        // the clipper may have turned the piece around
        const double a = loop.position_of(piece.points.front()), b = loop.position_of(piece.points.back());
        const double middle = loop.position_of(Point((piece.points[0] + piece.points[1]) / 2));
        const double from   = loop.wrap(middle - a) <= 0.5 * length ? loop.wrap(a) : loop.wrap(b);
        spans.push_back({length - from < tiny ? 0. : from, 0.});
        spans.back().to = spans.back().from + l;
    }
    std::sort(spans.begin(), spans.end(), [](const Span &a, const Span &b) { return a.from < b.from; });
    if (spans.size() > 1 && spans.front().from < tiny && spans.back().to > length - tiny) {
        spans.back().to += spans.front().to - spans.front().from;
        spans.erase(spans.begin());
    }
    return spans;
}

// Held at both ends and more or less straight? Not a line that runs out into the air, turns there and comes back.
inline bool is_bridge(const Loop &loop, const Span &air)
{
    const double length = air.to - air.from;
    if (length < scale_(MIN_LENGTH) || length >= loop.length() - 10.)
        return false;
    const Point  a = loop.at(air.from), b = loop.at(air.to);
    const Vec2d  across = (b - a).cast<double>();
    const double chord  = across.norm();
    if (chord < STRAIGHT * length)
        return false;
    const double look = std::min(scale_(0.5), length / 3.);
    const Vec2d  first = (loop.at(air.from + look) - a).cast<double>(), last = (b - loop.at(air.to - look)).cast<double>();
    return first.dot(across) >= END_SLOPE * first.norm() * chord && last.dot(across) >= END_SLOPE * last.norm() * chord;
}

// Held at both ends, but not straight.
inline bool is_curve(const Loop &loop, const Span &air)
{
    const double length = air.to - air.from;
    return length >= scale_(MIN_LENGTH) && length < loop.length() - 10. &&
           (loop.at(air.to) - loop.at(air.from)).cast<double>().norm() >= CURVED * length;
}

// Every bridge with its grip, in the order of the loop. Those that touch or nearly touch are one.
inline std::vector<Span> with_grip(const std::vector<Span> &bridges, double length)
{
    std::vector<Span> out;
    for (const Span &bridge : bridges) {
        const Span span{bridge.from - scale_(GRIP), bridge.to + scale_(GRIP)};
        if (!out.empty() && span.from - out.back().to < scale_(MIN_GROUND))
            out.back().to = std::max(out.back().to, span.to);
        else
            out.emplace_back(span);
    }
    // around the start of the loop
    if (out.size() > 1 && out.front().from + length - out.back().to < scale_(MIN_GROUND)) {
        out.front() = {out.back().from - length, std::max(out.front().to, out.back().to - length)};
        out.pop_back();
    }
    if (out.size() == 1 && out.front().from + length - out.front().to < scale_(MIN_GROUND))
        out.front() = {0., length};
    return out;
}

// The areas of all wall bridges of a layer with their grips; what touches is one area. `slices` is the layer, `below` the one
// that carries it.
inline ExPolygons find(const ExPolygons &slices, const ExPolygons &below, const Walls &walls)
{
    if (slices.empty() || below.empty() || walls.count < 1 || walls.outer_width <= 0. || walls.spacing <= 0.)
        return {};
    // Rounded like the walls of Arachne: a pointed inset would leave out the tip of a notch.
    const auto inset_by = [](const ExPolygon &island, double mm) { return offset_ex(island, -float(scale_(mm)), ClipperLib::jtRound, scale_(0.01)); };
    // Nearly every layer ends here: nothing reaches far beyond the layer below.
    const ExPolygons far = diff_ex(slices, offset(below, float(scale_((BESIDE_GROUND + 0.5) * walls.outer_width))));
    if (far.empty())
        return {};
    const BoundingBox far_box = get_extents(far);

    struct Line
    {
        Loop              loop;
        double            band; // mm, on both sides
        std::vector<Span> bridges, curves;
    };
    std::vector<Line> lines;
    const auto add_loops = [&](const ExPolygons &inset, const Polygons &ground, const Polygons &wide_ground, double band) {
        for (const Polygon &polygon : to_polygons(inset)) {
            if (polygon.points.size() < 3 || !get_extents(polygon).overlap(far_box))
                continue;
            Line line{Loop(polygon), band, {}, {}};
            for (const Span &air : air_of(line.loop, ground)) {
                const bool bridge = is_bridge(line.loop, air);
                if ((bridge || is_curve(line.loop, air)) && !diff_pl(line.loop.cut(air), wide_ground).empty())
                    (bridge ? line.bridges : line.curves).emplace_back(air);
            }
            if (!line.bridges.empty() || !line.curves.empty())
                lines.emplace_back(std::move(line));
        }
    };

    const double   width       = walls.outer_width;
    const Polygons ground      = offset(below, float(scale_(0.5 * width)));
    const Polygons wide_ground = offset(below, float(scale_(BESIDE_GROUND * width)));
    for (const ExPolygon &island : slices) {
        if (!get_extents(island).overlap(far_box))
            continue;
        const ExPolygons outer = inset_by(island, 0.5 * width);
        for (int wall = 0; wall < walls.count; ++wall) {
            const ExPolygons inset = wall == 0 ? outer : inset_by(island, 0.5 * width + wall * walls.spacing);
            if (inset.empty())
                break;
            add_loops(inset, ground, wide_ground, 0.5 * std::max(width, walls.spacing) + 0.02);
        }
        // Too thin for a line on both sides: Arachne prints it as one thin line.
        const ExPolygons thin = opening_ex(diff_ex(ExPolygons{island}, offset_ex(outer, float(scale_(0.6 * width)))), float(scale_(0.05 * width)));
        if (!thin.empty() && get_extents(thin).overlap(far_box))
            add_loops(inset_by(island, 0.25 * width), offset(below, float(scale_(0.75 * width))),
                      offset(below, float(scale_((BESIDE_GROUND + 0.25) * width))), 0.27 * width);
    }

    const auto band_of = [](const Line &line, const Span &span, double wider) {
        return offset(line.loop.cut(span), float(scale_(line.band + wider)), ClipperLib::jtRound, scale_(0.01), ClipperLib::etOpenButt);
    };
    Polygons beside; // the bridges and the next wall
    for (const Line &line : lines)
        for (const Span &air : line.bridges)
            append(beside, band_of(line, air, walls.spacing));
    if (beside.empty())
        return {};
    beside = union_(beside);
    Polygons bands;
    for (Line &line : lines) {
        for (const Span &air : line.curves)
            if (!intersection_pl(line.loop.cut(air), beside).empty())
                line.bridges.emplace_back(air);
        std::sort(line.bridges.begin(), line.bridges.end(), [](const Span &a, const Span &b) { return a.from < b.from; });
        for (const Span &span : with_grip(line.bridges, line.loop.length()))
            append(bands, band_of(line, span, 0.));
    }
    // together with the narrow gaps between them, where another line may fit in
    return closing_ex(bands, float(scale_(0.75 * width)));
}

} // namespace WallBridges
} // namespace Slic3r

#endif // slic3r_WallBridges_hpp_
