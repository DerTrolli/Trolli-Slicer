#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <utility>

// Trolli Slicer: height gradients of the Color Mixing "Gradient" mode with more than two filaments, and on layers too
// thin to split. Plain standard C++, so trolli/tools/tests can check it without the slicer.
//
// sample() is ported from Snapmaker Orca 2.5.0-alpha (branch release_2.5.0, commit 1dbede2154,
// src/libslic3r/MixedFilament/GradientPreview.cpp, sample_mixed_gradient), AGPL-3.0, with evenly spaced stops.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace Slic3r {
namespace MixedGradient {

inline constexpr size_t MAX_COLOURS = 4;

// Full width, as a share of the whole gradient, over which a middle colour is printed pure.
inline constexpr double SOLID_WINDOW = 0.03;

// What one height of the gradient is made of: `share_upper` of colour `upper`, the rest of colour `lower`.
// A pure colour has lower == upper.
struct Sample
{
    unsigned int lower       = 0;
    unsigned int upper       = 0;
    double       share_upper = 0.;
};

// ids are the filament ids from the bottom of the gradient to its top; t is the height as 0..1. Only two neighbouring
// colours are ever mixed.
inline Sample sample(const std::vector<unsigned int> &ids, double t)
{
    const size_t n = ids.size();
    if (n == 0)
        return {};
    if (n == 1)
        return { ids.front(), ids.front(), 0. };
    t = std::isfinite(t) ? std::clamp(t, 0., 1.) : 0.;

    const double span       = 1. / double(n - 1);
    const double half_solid = std::min(0.5 * SOLID_WINDOW, 0.5 * span);
    for (size_t colour = 1; colour + 1 < n; ++colour)
        if (std::abs(t - double(colour) * span) <= half_solid)
            return { ids[colour], ids[colour], 0. };

    for (size_t i = 0; i + 1 < n; ++i) {
        const double lo = double(i) * span + (i > 0 ? half_solid : 0.);
        const double hi = double(i + 1) * span - (i + 2 < n ? half_solid : 0.);
        if (t > hi && i + 2 < n)
            continue;
        const double midpoint = (double(i) + 0.5) * span;
        const double share    = t <= midpoint ? 0.5 * (t - lo) / (midpoint - lo) : 0.5 + 0.5 * (t - midpoint) / (hi - midpoint);
        return { ids[i], ids[i + 1], std::clamp(share, 0., 1.) };
    }
    return { ids.back(), ids.back(), 0. };
}

// The share of the lower of two filaments over the height, for the two-colour gradient the slicer already had:
// linear from `start` to `end`.
inline double two_colour_share(double start, double end, double t)
{
    return std::clamp(start + (end - start) * t, 0.01, 0.99);
}

// A layer is split into two passes of at least `min_pass` each, so a thin layer can only be split near the middle
// (0.08 mm with 0.04 mm passes: 50/50 and nothing else). Below this, whole layers are given to one colour or the other.
inline bool too_thin_to_split(double layer_height, double min_pass)
{
    return layer_height - 2. * min_pass < 0.25 * layer_height;
}

// Spreads whole layers so that their running share follows `share_first`. `balance` starts at 0 and is carried from
// layer to layer. Returns true if this layer gets the first colour.
inline bool pick_first(double share_first, double &balance)
{
    balance += std::clamp(share_first, 0., 1.);
    if (balance >= 0.5 - 1e-9) {
        balance -= 1.;
        return true;
    }
    return false;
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

// The two passes of one tilted layer. Positions are in mm in the coordinates the object was sliced in.
// The lower pass is bottom_height(x, y) thick and prints at z0 + that; the upper pass fills up to z0 + height.
struct PassSurface
{
    double gx = 0., gy = 0., c = 0.;  // gradient position t = gx * x + gy * y + c (0 = start, 1 = end of the gradient)
    double start = 0.8, end = 0.2;    // two filaments: share of the upper pass filament at t = 0 and t = 1
    int    colours = 2;               // 2 to 4 filaments
    double z0 = 0., height = 0.;      // the layer
    double min_h = 0., max_h = 0.;    // limits of either pass

    double t_at(double x, double y) const { return std::clamp(gx * x + gy * y + c, 0., 1.); }

    // Share of the lower pass filament. With 3 or 4 filaments it zigzags 0 -> 1 -> 0, so that the pass height stays
    // continuous where the pair of filaments changes (see segment_filaments()).
    double bottom_share(double t) const
    {
        if (colours <= 2)
            return 1. - two_colour_share(start, end, t);
        const double f = std::clamp(t, 0., 1.) * double(colours - 1);
        const int    k = std::min(int(f), colours - 2);
        const double u = f - double(k);
        return (k % 2 == 0) ? u : 1. - u;
    }

    double bottom_height(double x, double y) const
    {
        const double lo = std::min(min_h, 0.5 * height);
        const double hi = std::max(lo, std::min(max_h > 0. ? max_h : height, height - lo));
        const double least = std::max(lo, height - hi);
        if (least > hi)
            return 0.5 * height; // a layer too thick for two passes within the limits: split it evenly
        return std::clamp(bottom_share(t_at(x, y)) * height, least, hi);
    }
};

// Which two stops (indices into the bottom-to-top list) print segment k of a 3 or 4 colour gradient: lower pass, upper pass.
inline std::pair<int, int> segment_filaments(int k)
{
    return (k % 2 == 0) ? std::make_pair(k + 1, k) : std::make_pair(k, k + 1);
}

} // namespace MixedGradient
} // namespace Slic3r
