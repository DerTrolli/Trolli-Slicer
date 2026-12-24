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

inline long floor_mod(long value, long n)
{
    const long rest = value % n;
    return rest < 0 ? rest + n : rest;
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

    unsigned int from(long segment) const { return stops[size_t(floor_mod(segment, long(stops.size())))]; }
    unsigned int to(long segment) const { return stops[size_t(floor_mod(segment + 1, long(stops.size())))]; }

    // Share of to(segment) at s, the rest is from(segment).
    double share_to(double s, long segment) const
    {
        const double u = std::isfinite(s) ? std::clamp(s - double(segment), 0., 1.) : 0.;
        return share_first + (share_last - share_first) * u;
    }
};

// The two filaments at one position. A pure colour has first == second.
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
    const double share = course.share_to(s, k);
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
    const bool   to_first = floor_mod(k, 2) == 0;
    cut.whole       = false;
    cut.lower       = to_first ? to : from;
    cut.upper       = to_first ? from : to;
    cut.lower_share = to_first ? printed : 1. - printed;
    return cut;
}

// ---- Gradient locked to the model ---------------------------------------------------------------------------------
// The lock is one direction per gradient filament, in the coordinates of the painted mesh: "up" as it was when the
// gradient was first painted. It is stored next to the paint as "id:x,y,z;id:x,y,z".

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
// The two passes of a layer the gradient runs across at an angle, in one segment. The lower pass is bottom_height(x, y)
// thick and prints that high above z0, the upper pass fills up to z0 + height.
// Not used yet: until gradients can turn with the model, every gradient runs straight up and its passes are flat.
struct PassSurface
{
    double gx = 0., gy = 0., c = 0.;         // s = gx * x + gy * y + c
    long   segment    = 0;
    double share_first = 0., share_last = 1.; // see GradientCourse
    double z0 = 0., height = 0.;             // the layer
    double smallest = 0.;                    // see PassLimits

    bool operator==(const PassSurface &o) const
    {
        return gx == o.gx && gy == o.gy && c == o.c && segment == o.segment && share_first == o.share_first &&
               share_last == o.share_last && z0 == o.z0 && height == o.height && smallest == o.smallest;
    }

    double bottom_height(double x, double y) const
    {
        const double u     = std::clamp(gx * x + gy * y + c - double(segment), 0., 1.);
        const double share = share_first + (share_last - share_first) * u;
        return std::clamp((floor_mod(segment, 2) == 0 ? share : 1. - share) * height, smallest, height - smallest);
    }
    // highest change of the pass height per mm
    double steepness() const { return std::hypot(gx, gy) * height * std::abs(share_last - share_first); }
};

} // namespace MixedGradient
} // namespace Slic3r
