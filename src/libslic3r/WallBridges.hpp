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
constexpr double MIN_GRIP     = 1.5;  // mm, what is left of it where the outer wall ends on the inner one, or where the ground is short
constexpr double MIN_LENGTH   = 0.8;  // mm of air, a line gets over less than that anyway
constexpr double MIN_GROUND   = 3.;   // mm, a shorter wall between two bridges belongs to them
constexpr double STRAIGHT     = 0.8;  // distance of the ends / length of the line
constexpr double END_SLOPE    = 0.5;  // cosine of the angle between the line at its ends and the straight way across
constexpr double CURVED       = 0.4;  // distance of the ends / length for a curved line
constexpr double DEPTH        = 0.1;  // a curved bridge gets that far away from the ground, in lengths of the line: not a ledge along a round wall
constexpr double ACROSS       = 0.33; // that much of the straight way between the ends of a bridge is over air
constexpr double BESIDE_GROUND = 1.;  // line widths from the ground to the middle of the innermost wall; a nearer one is a steep overhang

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

// A piece of a loop over open air, the next wall inside is no help there.
struct Air
{
    enum Kind { Open, Curve, Bridge }; // Open: held at one side or not at all, Curve: a small bow over a gap
    Span span;
    Kind kind = Open;
};

// The wall on solid ground from one piece over the air to the next one.
inline double ground_after(const std::vector<Air> &air, size_t i, double length)
{
    return i + 1 < air.size() ? air[i + 1].span.from - air[i].span.to : air.front().span.from + length - air.back().span.to;
}

// Every bridge with its grip, in the order of the loop. Those that touch or nearly touch are one. `air` is in the order of the loop.
inline std::vector<Span> with_grip(const std::vector<Air> &air, double length)
{
    // The wall next to the bridge may go out into the air again: it needs its part of the ground for itself.
    const auto grip = [](double ground, Air::Kind next) {
        return next == Air::Bridge ? scale_(GRIP) : std::clamp(ground - scale_(MIN_GRIP), 0., scale_(GRIP));
    };
    std::vector<Span> out;
    for (size_t i = 0; i < air.size(); ++i) {
        if (air[i].kind != Air::Bridge)
            continue;
        const size_t before = i > 0 ? i - 1 : air.size() - 1, after = i + 1 < air.size() ? i + 1 : 0;
        const Span   span{air[i].span.from - grip(ground_after(air, before, length), air[before].kind),
                          air[i].span.to + grip(ground_after(air, i, length), air[after].kind)};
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
    const ExPolygons beyond = diff_ex(slices, offset(below, float(scale_((BESIDE_GROUND + 0.5) * walls.outer_width))));
    if (beyond.empty())
        return {};
    const BoundingBox far_box = get_extents(beyond);

    struct Line
    {
        Loop             loop;
        double           band; // mm, on both sides
        std::vector<Air> air;
    };
    std::vector<Line> lines;
    // `beside`: mm from the ground to the middle of a line that nothing beside it holds
    const auto add_loops = [&](const ExPolygons &inset, double half_width, double beside, double band) {
        Polygons ground, wide_ground, chord_ground; // made when a loop comes near the air
        for (const Polygon &polygon : to_polygons(inset)) {
            if (polygon.points.size() < 3 || !get_extents(polygon).overlap(far_box))
                continue;
            if (ground.empty()) {
                ground       = offset(below, float(scale_(half_width)));
                wide_ground  = offset(below, float(scale_(beside)));
                chord_ground = offset(below, float(scale_(half_width + 0.1)));
            }
            Line line{Loop(polygon), band, {}};
            for (const Span &span : air_of(line.loop, ground)) {
                const double length = span.to - span.from;
                if (length < scale_(MIN_LENGTH) || diff_pl(line.loop.cut(span), wide_ground).empty())
                    continue;
                Air air{span, Air::Open};
                if (const bool straight = is_bridge(line.loop, span); straight || is_curve(line.loop, span)) {
                    // On a ledge the straight way from end to end runs back over the ground.
                    const Polyline across(line.loop.at(span.from), line.loop.at(span.to));
                    if (total_length(diff_pl(across, chord_ground)) >= ACROSS * across.length())
                        air.kind = straight || !diff_pl(line.loop.cut(span), offset(below, float(scale_(half_width) + DEPTH * length))).empty() ? Air::Bridge : Air::Curve;
                }
                line.air.emplace_back(air);
            }
            if (!line.air.empty())
                lines.emplace_back(std::move(line));
        }
    };

    const double width = walls.outer_width;
    for (const ExPolygon &island : slices) {
        if (!get_extents(island).overlap(far_box))
            continue;
        const ExPolygons outer = inset_by(island, 0.5 * width);
        for (int wall = 0; wall < walls.count; ++wall) {
            const ExPolygons inset = wall == 0 ? outer : inset_by(island, 0.5 * width + wall * walls.spacing);
            if (inset.empty())
                break;
            // a wall with another one inside is only a bridge if that one is in the air as well
            const double beside = wall + 1 < walls.count ? std::max(BESIDE_GROUND * width, 0.5 * width + walls.spacing) : BESIDE_GROUND * width;
            add_loops(inset, 0.5 * width, beside, 0.5 * std::max(width, walls.spacing) + 0.02);
        }
        // Too thin for a line on both sides: Arachne prints it as one thin line.
        const ExPolygons thin = opening_ex(diff_ex(ExPolygons{island}, offset_ex(outer, float(scale_(0.6 * width)))), float(scale_(0.05 * width)));
        if (!thin.empty() && get_extents(thin).overlap(far_box))
            add_loops(inset_by(island, 0.25 * width), 0.75 * width, (BESIDE_GROUND + 0.25) * width, 0.27 * width);
    }

    const auto band_of = [](const Line &line, const Span &span, double wider) {
        if (span.to - span.from >= line.loop.length() - 10.)
            return contour_to_polygons(Polygon(Points(line.loop.points().begin(), line.loop.points().end() - 1)), float(scale_(2. * (line.band + wider))),
                                       ClipperLib::jtRound, scale_(0.01));
        return offset(line.loop.cut(span), float(scale_(line.band + wider)), ClipperLib::jtRound, scale_(0.01), ClipperLib::etOpenButt);
    };
    // What belongs to a bridge becomes one as well, until nothing is left that does.
    for (bool changed = true; changed;) {
        changed = false;
        Polygons beside; // the bridges and the next wall
        for (const Line &line : lines)
            for (const Air &air : line.air)
                if (air.kind == Air::Bridge)
                    append(beside, band_of(line, air.span, walls.spacing));
        if (beside.empty())
            return {};
        beside = union_(beside);
        for (Line &line : lines) {
            const double length = line.loop.length();
            for (Air &air : line.air) {
                if (air.kind == Air::Bridge)
                    continue;
                // the notch at the top of an arch, or a wall in the air along a bridge
                const double along = total_length(intersection_pl(line.loop.cut(air.span), beside));
                if (air.kind == Air::Curve ? along > 0. : along >= 0.5 * (air.span.to - air.span.from)) {
                    air.kind = Air::Bridge;
                    changed  = true;
                }
            }
            // The ground between is too short for the ends of two filaments.
            for (size_t i = 0; line.air.size() > 1 && i < line.air.size(); ++i) {
                Air &one = line.air[i], &next = line.air[i + 1 < line.air.size() ? i + 1 : 0];
                if ((one.kind == Air::Bridge) != (next.kind == Air::Bridge) && ground_after(line.air, i, length) < scale_(2. * MIN_GRIP)) {
                    one.kind = next.kind = Air::Bridge;
                    changed  = true;
                }
            }
        }
    }
    Polygons bands;
    for (const Line &line : lines)
        for (const Span &span : with_grip(line.air, line.loop.length()))
            append(bands, band_of(line, span, 0.));
    // together with the narrow gaps between them, where another line may fit in
    return closing_ex(bands, float(scale_(0.75 * width)));
}

// The setting "Extra perimeters on overhangs" fills undersides with more walls, inside of the normal ones. All of them are lines
// over air: one area for every underside, with a grip around it. `reach`: mm from the ground that such a line needs to be in the air.
inline ExPolygons find_extra(const ExPolygons &slices, const ExPolygons &below, const Walls &walls, double reach)
{
    if (slices.empty() || below.empty() || walls.count < 1 || walls.outer_width <= 0. || walls.spacing <= 0.)
        return {};
    const ExPolygons inside = offset_ex(slices, -float(scale_(0.5 * walls.outer_width + (walls.count - 0.5) * walls.spacing)));
    const ExPolygons air    = opening_ex(diff_ex(inside, offset(below, float(scale_(reach)))), float(scale_(0.25 * walls.spacing)));
    // these walls reach one line further onto the ground than there are walls
    return air.empty() ? air : intersection_ex(offset_ex(air, float(scale_(reach + std::max(GRIP, (walls.count + 2) * walls.spacing)))), inside);
}

} // namespace WallBridges
} // namespace Slic3r

#endif // slic3r_WallBridges_hpp_
