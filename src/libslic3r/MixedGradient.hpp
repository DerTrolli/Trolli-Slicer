#pragma once

// Trolli Slicer: colour gradients of the Color Mixing "Gradient" mode, 2 to 4 filaments. Plain standard C++, so that the
// maths tests (tests/libslic3r/test_mixed_gradient.cpp) cover it without the slicer. The slicer, the mix window and the
// 3D preview all use GradientCourse, so they agree.
//
// The idea of a pure stretch around every colour (PURE_SHARE) comes from Snapmaker Orca 2.5.0-alpha (branch release_2.5.0,
// commit 1dbede2154, src/libslic3r/MixedFilament/GradientPreview.cpp, sample_mixed_gradient), AGPL-3.0.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace Slic3r {
namespace MixedGradient {

inline constexpr size_t MAX_COLOURS = 4;

// Shares of a filament below this are not printed: 2 % would be one visible stripe every few millimetres.
inline constexpr double PURE_SHARE = 0.03;

// The nozzle may climb or sink by this much per mm while it prints a tilted pass. The limit is the one of FullSpectrum's
// "Adaptive Local-Z" (OrcaSlicer-FullSpectrum v0.9.12, src/libslic3r/ImageMap/AdaptiveLocalZRenderer.cpp), AGPL-3.0.
inline constexpr double MAX_PASS_SLOPE = 0.12;

inline long floor_mod(long value, long n)
{
    const long rest = value % n;
    return rest < 0 ? rest + n : rest;
}

// ---- How strongly a filament colours -------------------------------------------------------------------------------
// The more see-through a filament is (its transmission distance, TD, in mm), the more of it a mix needs to show its colour:
// its strength is 1 / TD. The gradients count in shares of what is SEEN. What is printed follows from the strengths of the
// two filaments. The idea to weigh shares with the TD is the one of OrcaSlicer-FullSpectrum
// (src/libslic3r/FullSpectrumKSPairResidual.cpp), AGPL-3.0. With equal strengths both shares are the same.

// Not more than this between two filaments: 4 times as much is already a mix of 20 to 80 for what should look half and half.
inline constexpr double MAX_STRENGTH_RATIO = 4.;

// The share of `to` that has to be printed, so that its share looks like `seen`.
inline double printed_share(double seen, double strength_from, double strength_to)
{
    return seen * strength_from / (seen * strength_from + (1. - seen) * strength_to);
}
// The other way round.
inline double seen_share(double printed, double strength_from, double strength_to)
{
    return printed * strength_to / (printed * strength_to + (1. - printed) * strength_from);
}

// Of the filaments of one gradient, from their TDs. All 1 if one of them is not known.
inline std::array<double, MAX_COLOURS> strengths_of(const std::vector<double> &tds)
{
    std::array<double, MAX_COLOURS> out;
    out.fill(1.);
    if (tds.empty() || tds.size() > MAX_COLOURS || std::any_of(tds.begin(), tds.end(), [](double td) { return !(td > 0.) || !std::isfinite(td); }))
        return out;
    // the weakest one counts as 1
    const double weakest = *std::max_element(tds.begin(), tds.end());
    for (size_t i = 0; i < tds.size(); ++i)
        out[i] = std::min(weakest / tds[i], MAX_STRENGTH_RATIO);
    return out;
}

// ---- What a gradient looks like in space ---------------------------------------------------------------------------
// The position along the gradient is counted in segments, s. One segment blends one filament into the next: at whole
// numbers of s a filament is pure. All positions are in mm.

struct GradientCourse
{
    std::array<double, 3>     dir{0., 0., 1.};   // unit vector, in the frame being sliced or drawn
    double                    origin_mm = 0.;    // dir . p where the gradient starts
    double                    length_mm = 1.;    // of one repeat, or of the whole gradient without repeat
    bool                      circular  = false; // blends back to the first filament at its end
    bool                      repeating = false; // goes on beyond length_mm in both directions
    std::vector<unsigned int> stops;             // filament ids, 1-based, 2 to MAX_COLOURS, from the start to the end
    // Older mixes of two filaments run from 20 % to 80 % only: the share of the second filament at both ends.
    double                    share_first = 0.;
    double                    share_last  = 1.;
    std::array<double, MAX_COLOURS> strengths{1., 1., 1., 1.}; // of the stops, see strengths_of()

    bool valid() const { return stops.size() >= 2 && length_mm > 0.; }
    // From where to where the colours run, along dir. A repeat has a length of its own and only starts at lo.
    void set_range(double lo, double hi)
    {
        origin_mm = lo;
        if (!repeating)
            length_mm = std::max(hi - lo, 0.01);
    }
    // Below this length the colour changes by more than 12 % of a layer from one layer to the next, which shows as steps.
    double shortest_smooth_length(double layer_height) const { return layer_height * double(segments()) / 0.12; }

    double strength_from(long segment) const { return strengths[size_t(floor_mod(segment, long(std::min(stops.size(), MAX_COLOURS))))]; }
    double strength_to(long segment) const { return this->strength_from(segment + 1); }

    long segments() const { return long(circular ? stops.size() : stops.size() - 1); }

    // Not limited to the gradient; the functions below do that.
    double s_at(double x, double y, double z) const
    {
        return (dir[0] * x + dir[1] * y + dir[2] * z - origin_mm) / length_mm * double(segments());
    }

    // The segment s lies in. It keeps counting through all repeats and may be negative.
    long segment_at(double s) const
    {
        if (!std::isfinite(s))
            return 0;
        const long k = long(std::floor(s));
        return repeating ? k : std::clamp(k, 0L, segments() - 1);
    }

    // Leans so little that the colours of a layer are the same everywhere (less than 0.05 mm over a whole print bed).
    bool upright() const { return std::hypot(dir[0], dir[1]) < 1e-4; }

    unsigned int from(long segment) const { return stops[size_t(floor_mod(segment, long(stops.size())))]; }
    unsigned int to(long segment) const { return stops[size_t(floor_mod(segment + 1, long(stops.size())))]; }

    // Which of the two filaments of a segment prints first, in the lower pass. Normally the two turn around in every second
    // segment, see cut_at(). With `ranked` it is always the one with the lower number: then at least one filament of the plate
    // is never needed in a lower pass, which saves one tool change per layer (experimental).
    bool ranked = false;
    bool to_is_lower(long segment) const { return ranked ? this->to(segment) < this->from(segment) : floor_mod(segment, 2) == 0; }
    // Does the filament of a stop print in the lower pass on both of its sides?
    bool stop_is_lower(long stop) const
    {
        const bool has_left = repeating || stop > 0, has_right = repeating || stop < this->segments();
        return (!has_left || this->to_is_lower(stop - 1)) && (!has_right || !this->to_is_lower(stop));
    }

    // Share of to(segment) at s as it should look, the rest is from(segment).
    double seen_to(double s, long segment) const
    {
        const double u = std::isfinite(s) ? std::clamp(s - double(segment), 0., 1.) : 0.;
        return share_first + (share_last - share_first) * u;
    }
    // The same as it has to be printed.
    double share_to(double s, long segment) const
    {
        return printed_share(this->seen_to(s, segment), this->strength_from(segment), this->strength_to(segment));
    }
    // Where in the segment, from 0 to 1, a printed share is reached.
    double place_of(double printed, long segment) const
    {
        const double range = share_last - share_first;
        return std::abs(range) < 1e-9 ? 0. :
               std::clamp((seen_share(printed, this->strength_from(segment), this->strength_to(segment)) - share_first) / range, 0., 1.);
    }
};

// The two filaments at one position as they should look. A pure colour has first == second.
struct Sample
{
    unsigned int first        = 0;
    unsigned int second       = 0;
    double       share_second = 0.;
};

// What the eye sees at s, averaged over a few layers. Used by the pictures; the slicer uses cut_at() below.
inline Sample sample(const GradientCourse &course, double s)
{
    if (!course.valid())
        return {};
    const long   k     = course.segment_at(s);
    const double share = course.seen_to(s, k);
    if (share < PURE_SHARE)
        return {course.from(k), course.from(k), 0.};
    if (share > 1. - PURE_SHARE)
        return {course.to(k), course.to(k), 0.};
    return {course.from(k), course.to(k), share};
}

// ---- How a layer prints a share ------------------------------------------------------------------------------------
// A layer is split into two passes of different thickness, one filament each. The limits of a pass limit the share: with
// passes of 0.04 to 0.16 mm, a layer of 0.2 mm can do 20 % to 80 %. Everything beyond is spread over the layers.

struct PassLimits
{
    bool   split    = false; // the layer can be printed in two passes
    double smallest = 0.;    // height of the thinnest pass (mm)

    PassLimits() = default;
    PassLimits(double layer_height, double min_pass, double max_pass)
    {
        // Close to twice the thinnest pass only about 50/50 is left (0.08 mm with 0.04 mm passes). Two passes for that
        // would cost time and win nothing: whole layers do it as well.
        if (layer_height <= 0. || layer_height - 2. * min_pass < 0.25 * layer_height)
            return;
        split = true;
        // A layer too thick for two passes within the limits is split evenly.
        smallest = std::min(std::max(min_pass, max_pass > 0. ? layer_height - max_pass : 0.), 0.5 * layer_height);
    }
};

// A number between 0 and 1 for every layer. Any few layers in a row have theirs spread evenly (golden ratio).
inline double layer_threshold(size_t layer_id)
{
    return std::fmod(double(layer_id + 1) * 0.6180339887498949, 1.);
}

// What one layer prints at one position. `whole`: one pass of full height in `upper`. Otherwise `lower` prints first,
// lower_share of the layer thick, and `upper` fills up to the top of the layer.
struct Cut
{
    bool         whole       = true;
    unsigned int lower       = 0;
    unsigned int upper       = 0;
    double       lower_share = 0.;

    // the filament with the larger share of this layer
    unsigned int main_filament() const { return !whole && lower_share > 0.5 ? lower : upper; }
};

// Where the wanted share is outside of what two passes can do, some layers print the nearest possible split and the
// others are pure, so that they average out to the wanted share. `threshold` is layer_threshold() of the layer.
inline Cut cut_at(const GradientCourse &course, double s, double layer_height, const PassLimits &limits, double threshold)
{
    Cut cut;
    if (!course.valid())
        return cut;
    const long         k     = course.segment_at(s);
    const double       share = course.share_to(s, k);
    const unsigned int from = course.from(k), to = course.to(k);
    const auto         pure = [&cut](unsigned int filament) {
        cut.upper = filament;
        return cut;
    };
    if (share < PURE_SHARE)
        return pure(from);
    if (share > 1. - PURE_SHARE)
        return pure(to);
    if (!limits.split)
        return pure(share > threshold ? to : from);

    const double least = limits.smallest / layer_height;
    if (share < least * threshold)
        return pure(from);
    if (1. - share < least * threshold)
        return pure(to);
    // Every second segment turns the two around. The filament that two segments share then stays in the same pass, and the
    // height of the passes changes smoothly from one segment to the next. This has to count through all repeats: a circle
    // of three filaments has an odd number of segments.
    const double printed = std::clamp(share, least, 1. - least);
    const bool   to_first = course.to_is_lower(k);
    cut.whole       = false;
    cut.lower       = to_first ? to : from;
    cut.upper       = to_first ? from : to;
    cut.lower_share = to_first ? printed : 1. - printed;
    return cut;
}

// Up to this share, and from 1 minus this share on, a layer that can be split is pure.
inline double pure_share(double layer_height, const PassLimits &limits, double threshold)
{
    return std::max(PURE_SHARE, limits.smallest / layer_height * threshold);
}

// A stretch of a layer, in s, that prints in one way.
struct Strip
{
    double from = 0.;
    double to   = 0.;
    Cut    cut;
};

// A layer that the gradient runs across at an angle, from s = lo to s = hi, cut where the way to print it changes. Between
// two such places the share still changes within a split strip, see PassSurface.
inline std::vector<Strip> cut_layer(const GradientCourse &course, double lo, double hi, double layer_height, const PassLimits &limits, double threshold)
{
    std::vector<Strip> strips;
    if (!course.valid() || !(hi > lo) || !std::isfinite(lo) || !std::isfinite(hi))
        return strips;
    // up to this share, and from 1 minus this share on, a layer is pure; without two passes there is only one border
    const double least  = limits.split ? pure_share(layer_height, limits, threshold) : 0.;
    const double single = std::clamp(threshold, PURE_SHARE, 1. - PURE_SHARE);
    const auto add = [&](double from, double to) {
        if (to - from < 1e-9)
            return;
        const Cut cut = cut_at(course, 0.5 * (from + to), layer_height, limits, threshold);
        if (!strips.empty()) {
            Cut &last = strips.back().cut;
            if (last.whole == cut.whole && last.upper == cut.upper && last.lower == cut.lower) {
                strips.back().to = to;
                return;
            }
        }
        strips.push_back({from, to, cut});
    };
    const long first = course.segment_at(lo), last = course.segment_at(hi);
    for (long k = first; k <= last; ++k) {
        const double start = k == first ? lo : double(k);
        const double end   = k == last ? hi : double(k + 1);
        double a = double(k) + course.place_of(limits.split ? least : single, k), b = double(k) + course.place_of(limits.split ? 1. - least : single, k);
        if (a > b)
            std::swap(a, b);
        a = std::clamp(a, start, end);
        b = std::clamp(b, start, end);
        add(start, a);
        add(a, b);
        add(b, end);
    }
    return strips;
}

// The two passes of a layer turn the filaments around in every second segment, see cut_at(). So the filament of a pure strip
// is either the lower one or the upper one of the split strips on both of its sides.
inline bool pure_strip_is_lower(const GradientCourse &course, const Strip &strip)
{
    long stop = std::lround(0.5 * (strip.from + strip.to));
    if (!course.repeating)
        stop = std::clamp(stop, 0L, course.segments());
    return course.stop_is_lower(stop);
}

// ---- Top and bottom faces ------------------------------------------------------------------------------------------
// Of two passes on top of each other only the upper one can be seen from above. So these faces mix side by side: every line
// of the infill has full height and one filament at each place, and out of many lines as many have it as its share is.

// Like layer_threshold(), for the lines next to each other; the number of a line may be negative.
inline double line_threshold(long line)
{
    const double x = double(line + 1) * 0.6180339887498949;
    return x - std::floor(x);
}

struct LinePiece
{
    double       end      = 1.; // as a part of the line; it starts where the piece before it ends
    unsigned int filament = 0;
};

// Where a straight line from s0 to s1 changes its filament. Pieces shorter than `shortest` (mm) go to their neighbour.
inline std::vector<LinePiece> cut_line(const GradientCourse &course, double s0, double s1, double length, double threshold, double shortest)
{
    std::vector<LinePiece> pieces;
    if (!course.valid() || !std::isfinite(s0) || !std::isfinite(s1))
        return pieces;
    if (std::abs(s1 - s0) < 1e-6) {
        pieces.push_back({1., cut_at(course, 0.5 * (s0 + s1), 1., PassLimits(), threshold).upper});
        return pieces;
    }
    std::vector<Strip> strips = cut_layer(course, std::min(s0, s1), std::max(s0, s1), 1., PassLimits(), threshold);
    if (s0 > s1)
        std::reverse(strips.begin(), strips.end());
    double start = 0.; // of the last piece
    for (const Strip &strip : strips) {
        const double from = pieces.empty() ? 0. : pieces.back().end;
        const double end  = ((s0 > s1 ? strip.from : strip.to) - s0) / (s1 - s0);
        if (pieces.empty()) {
            pieces.push_back({end, strip.cut.upper});
        } else if (pieces.back().filament == strip.cut.upper || (end - from) * length < shortest) {
            pieces.back().end = end;
        } else if ((from - start) * length < shortest) { // only the very first one can be that short
            pieces.back() = {end, strip.cut.upper};
        } else {
            start = from;
            pieces.push_back({end, strip.cut.upper});
        }
    }
    if (!pieces.empty())
        pieces.back().end = 1.;
    return pieces;
}

// ---- Gradient locked to the model ---------------------------------------------------------------------------------
// The lock is one direction per gradient filament, in the coordinates of the mesh of a part: "up" as it was when the
// gradient was first painted there or assigned. It is stored next to the paint as "id:x,y,z;id:x,y,z".

using Anchors = std::map<int, std::array<double, 3>>;

inline Anchors parse_anchors(const std::string &text)
{
    Anchors     out;
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t end = text.find(';', pos);
        if (end == std::string::npos)
            end = text.size();
        std::istringstream item(text.substr(pos, end - pos));
        item.imbue(std::locale::classic());
        int                   id = 0;
        std::array<double, 3> d{};
        char                  c0 = 0, c1 = 0, c2 = 0;
        if (item >> id >> c0 >> d[0] >> c1 >> d[1] >> c2 >> d[2] && c0 == ':' && c1 == ',' && c2 == ',' && id > 0 &&
            std::isfinite(d[0]) && std::isfinite(d[1]) && std::isfinite(d[2]) && (d[0] != 0. || d[1] != 0. || d[2] != 0.))
            out[id] = d;
        pos = end + 1;
    }
    return out;
}

inline std::string format_anchors(const Anchors &anchors)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out.precision(9);
    for (const auto &[id, d] : anchors)
        out << (out.tellp() > 0 ? ";" : "") << id << ':' << d[0] << ',' << d[1] << ',' << d[2];
    return out.str();
}

// ---- Tilted gradients ----------------------------------------------------------------------------------------------
// The two passes of a layer the gradient runs across at an angle. The lower pass is bottom_height(x, y) thick and prints
// that high above z0, the upper pass fills up to z0 + height. Because every second segment turns the two filaments around
// (see cut_at()), the height changes without steps over all segments and repeats: one surface serves the whole layer.
//
// Where a filament is pure it must not stop and start again, that would leave a mark on the wall. So it goes on in the pass it
// prints next door. If that is the lower pass, both passes print this filament there and nothing changes for the heights. If it
// is the upper pass, there is no lower one and the upper pass fills the whole layer, see upper_floor().
struct PassSurface
{
    double gx = 0., gy = 0., c = 0.;         // s = gx * x + gy * y + c
    long   segments    = 0;                  // of the whole gradient, 0 if it repeats without end
    double share_first = 0., share_last = 1.; // see GradientCourse
    double z0 = 0., height = 0.;             // the layer
    double smallest = 0.;                    // see PassLimits
    double pure     = 0.;                    // see pure_share(); 0 if the upper pass has a lower one below it everywhere
    std::array<double, MAX_COLOURS> strengths{1., 1., 1., 1.}; // see GradientCourse
    size_t stops    = 2;
    bool   ranked   = false;                            // see GradientCourse
    std::array<unsigned int, MAX_COLOURS> filaments{};  // of the stops, only set if ranked

    PassSurface() = default;
    // The layer from bottom_z to bottom_z + height, whose colours are those at middle_z.
    PassSurface(const GradientCourse &course, double middle_z, double bottom_z, double layer_height, const PassLimits &limits, double pure_share = 0.)
        : segments(course.repeating ? 0 : course.segments()), share_first(course.share_first), share_last(course.share_last)
        , z0(bottom_z), height(layer_height), smallest(limits.smallest), pure(pure_share), strengths(course.strengths)
        , stops(std::clamp(course.stops.size(), size_t(1), MAX_COLOURS)), ranked(course.ranked)
    {
        if (ranked)
            std::copy_n(course.stops.begin(), std::min(course.stops.size(), MAX_COLOURS), filaments.begin());
        const double per_mm = double(course.segments()) / course.length_mm;
        gx = course.dir[0] * per_mm;
        gy = course.dir[1] * per_mm;
        c  = course.s_at(0., 0., middle_z);
    }

    bool operator==(const PassSurface &o) const
    {
        return gx == o.gx && gy == o.gy && c == o.c && segments == o.segments && share_first == o.share_first &&
               share_last == o.share_last && z0 == o.z0 && height == o.height && smallest == o.smallest && pure == o.pure &&
               strengths == o.strengths && stops == o.stops && ranked == o.ranked && filaments == o.filaments;
    }

    double bottom_height(double x, double y) const { return std::clamp(this->lower_share(x, y) * height, smallest, height - smallest); }
    // Where the upper pass starts, above z0. Steps down to 0 where the upper pass fills the whole layer.
    double upper_floor(double x, double y) const
    {
        long         k     = 0;
        const double share = this->lower_share(x, y, k);
        if (share < pure || (ranked && share > 1. - pure && this->ends_in_upper_pass(k)))
            return 0.;
        return std::clamp(share * height, smallest, height - smallest);
    }
    // Where upper_floor() steps on the straight line from (x0, y0) to (x1, y1), as parts of the line, in no order.
    void append_upper_steps(double x0, double y0, double x1, double y1, std::vector<double> &out) const
    {
        const double range = share_last - share_first;
        const double s0 = gx * x0 + gy * y0 + c, s1 = gx * x1 + gy * y1 + c;
        if (pure <= 0. || std::abs(range) < 1e-9 || std::abs(s1 - s0) < 1e-9 || !std::isfinite(s0) || !std::isfinite(s1))
            return;
        long first = long(std::floor(std::min(s0, s1))), last = long(std::floor(std::max(s0, s1)));
        if (segments > 0) {
            first = std::clamp(first, 0L, segments - 1);
            last  = std::clamp(last, 0L, segments - 1);
        }
        for (long k = first; k <= last; ++k) {
            const auto add = [&](double share_to) {
                const double place = (seen_share(share_to, this->strength(k), this->strength(k + 1)) - share_first) / range;
                const double t     = (double(k) + place - s0) / (s1 - s0);
                if (place > 0. && place < 1. && t > 0. && t < 1.)
                    out.push_back(t);
            };
            add(this->to_is_lower(k) ? pure : 1. - pure);
            if (ranked && this->ends_in_upper_pass(k))
                add(this->to_is_lower(k) ? 1. - pure : pure);
        }
    }
    // highest change of the pass height per mm
    double steepness() const
    {
        // a printed share changes fastest at the end of the weaker filament, by the ratio of the two strengths
        double ratio = 1.;
        for (size_t i = 0; i < stops; ++i) {
            const double r = this->strength(long(i)) / this->strength(long(i) + 1);
            ratio = std::max({ratio, r, 1. / r});
        }
        return std::hypot(gx, gy) * height * std::abs(share_last - share_first) * ratio;
    }

private:
    double strength(long stop) const { return strengths[size_t(floor_mod(stop, long(stops)))]; }
    unsigned int filament(long stop) const { return filaments[size_t(floor_mod(stop, long(stops)))]; }
    bool to_is_lower(long k) const { return ranked ? this->filament(k + 1) < this->filament(k) : floor_mod(k, 2) == 0; }
    // Only if ranked: the lower filament of segment k is the upper one in the segment behind its stop. Where it is pure it
    // prints in the upper pass only, like the filaments that are the upper one on both sides.
    bool ends_in_upper_pass(long k) const
    {
        if (this->to_is_lower(k))
            return (segments == 0 || k + 1 < segments) && this->to_is_lower(k + 1);
        return (segments == 0 || k > 0) && !this->to_is_lower(k - 1);
    }
    double lower_share(double x, double y) const
    {
        long k = 0;
        return this->lower_share(x, y, k);
    }
    // the wanted share of the lower pass, before the limits of a pass; k is the segment
    double lower_share(double x, double y, long &k) const
    {
        const double s = gx * x + gy * y + c;
        k = long(std::floor(s));
        if (segments > 0)
            k = std::clamp(k, 0L, segments - 1);
        const double share = printed_share(share_first + (share_last - share_first) * std::clamp(s - double(k), 0., 1.), this->strength(k), this->strength(k + 1));
        return this->to_is_lower(k) ? share : 1. - share;
    }
};

} // namespace MixedGradient
} // namespace Slic3r
