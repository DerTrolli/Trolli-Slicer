#pragma once

// Trolli Slicer: how much of the plastic behind a wall or a face shows through it. Plain standard C++, so that a test covers it
// without the slicer (tests/libslic3r/test_show_through.cpp).
//
// TD (transmission distance) is measured with light shining THROUGH the plastic: at that thickness 10 % is left. A print is
// looked at from the front, there the plastic behind is hidden much earlier: Kromacut (AGPL-3.0, src/lib/calibration.ts,
// FRONTLIT_TD_SCALE) measured about a tenth of the TD on 8 filaments. The blending, in linear light, is Kromacut's as well
// (src/lib/autoPaintModel.ts). The tenth is uncertain, so a hint also has to hold with SURE_SCALE, see worth_a_hint().

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace Slic3r {
namespace ShowThrough {

inline constexpr double FRONT_SCALE = 0.1;  // hiding distance / TD
inline constexpr double SURE_SCALE  = 0.07; // the same if the filament hides better than expected
// CIEDE2000. Cyan infill behind two yellow walls, seen on a real print, comes out as 6.8 (2.9 with SURE_SCALE), a white base
// behind the same walls, which should stay quiet, as 4.8. The colour matching window calls up to 4 "good" and from 8 on "poor".
inline constexpr double HINT_DE     = 6.;
inline constexpr double SURE_DE     = 2.5;  // with SURE_SCALE
inline constexpr double MIN_AREA    = 100.; // mm2, smaller places are not worth a hint
inline constexpr double PI          = 3.14159265358979323846;

using Rgb = std::array<double, 3>; // linear light, 0 to 1

struct Plastic
{
    Rgb    colour{0., 0., 0.};
    double td = 0.; // mm, 0 = not known
    bool   known() const { return std::isfinite(td) && td > 0.; }
};

// "#RRGGBB" or "#RRGGBBAA". False if it is neither.
inline bool parse_colour(const std::string &hex, Rgb &out)
{
    if ((hex.size() != 7 && hex.size() != 9) || hex[0] != '#')
        return false;
    for (size_t i = 0; i < 3; ++i) {
        int value = 0;
        for (size_t k = 1 + 2 * i; k < 3 + 2 * i; ++k) {
            const char c     = hex[k];
            const int  digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0)
                return false;
            value = 16 * value + digit;
        }
        const double s = value / 255.;
        out[i] = s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    }
    return true;
}

// The part of the colour behind that is left after `thickness` mm, 0 to 1.
inline double left_of_behind(double thickness, double td, double scale = FRONT_SCALE)
{
    return td > 0. && scale > 0. ? std::pow(0.1, std::max(0., thickness) / (scale * td)) : 0.;
}

inline Rgb seen(const Plastic &front, const Rgb &behind, double thickness, double scale = FRONT_SCALE)
{
    const double left = left_of_behind(thickness, front.td, scale);
    Rgb out;
    for (size_t i = 0; i < 3; ++i)
        out[i] = front.colour[i] * (1. - left) + behind[i] * left;
    return out;
}

inline std::array<double, 3> to_lab(const Rgb &c)
{
    const auto f = [](double t) { return t > 0.008856 ? std::cbrt(t) : 7.787 * t + 16. / 116.; };
    const double x = f((0.4124564 * c[0] + 0.3575761 * c[1] + 0.1804375 * c[2]) / 0.95047);
    const double y = f(0.2126729 * c[0] + 0.7151522 * c[1] + 0.0721750 * c[2]);
    const double z = f((0.0193339 * c[0] + 0.1191920 * c[1] + 0.9503041 * c[2]) / 1.08883);
    return {116. * y - 16., 500. * (x - y), 200. * (y - z)};
}

// CIEDE2000 (Sharma, Wu, Dalal 2005)
inline double delta_e(const std::array<double, 3> &p, const std::array<double, 3> &q)
{
    const auto   pow7 = [](double v) { return std::pow(v, 7.); };
    const double c1 = std::hypot(p[1], p[2]), c2 = std::hypot(q[1], q[2]);
    const double cm7 = pow7(0.5 * (c1 + c2));
    const double g   = 0.5 * (1. - std::sqrt(cm7 / (cm7 + pow7(25.))));
    const double a1 = (1. + g) * p[1], a2 = (1. + g) * q[1];
    const double d1 = std::hypot(a1, p[2]), d2 = std::hypot(a2, q[2]);
    const auto   hue = [](double a, double b) {
        if (a == 0. && b == 0.)
            return 0.;
        const double h = std::atan2(b, a);
        return h < 0. ? h + 2. * PI : h;
    };
    const double h1 = hue(a1, p[2]), h2 = hue(a2, q[2]);
    const double dl = q[0] - p[0], dc = d2 - d1;
    double dh = 0., hm = h1 + h2;
    if (d1 * d2 > 0.) {
        dh = h2 - h1;
        dh += dh > PI ? -2. * PI : dh < -PI ? 2. * PI : 0.;
        hm = std::abs(h1 - h2) <= PI ? 0.5 * hm : hm < 2. * PI ? 0.5 * hm + PI : 0.5 * hm - PI;
    }
    const double dhh = 2. * std::sqrt(d1 * d2) * std::sin(0.5 * dh);
    const double lm = 0.5 * (p[0] + q[0]), dm = 0.5 * (d1 + d2);
    const double t  = 1. - 0.17 * std::cos(hm - PI / 6.) + 0.24 * std::cos(2. * hm) + 0.32 * std::cos(3. * hm + PI / 30.) - 0.2 * std::cos(4. * hm - 63. * PI / 180.);
    const double ex = (hm * 180. / PI - 275.) / 25.;
    const double rt = -std::sin(PI / 3. * std::exp(-ex * ex)) * 2. * std::sqrt(pow7(dm) / (pow7(dm) + pow7(25.)));
    const double sl = 1. + 0.015 * (lm - 50.) * (lm - 50.) / std::sqrt(20. + (lm - 50.) * (lm - 50.));
    const double sc = 1. + 0.045 * dm, sh = 1. + 0.015 * dm * t;
    return std::sqrt(std::max(0., dl * dl / (sl * sl) + dc * dc / (sc * sc) + dhh * dhh / (sh * sh) + rt * (dc / sc) * (dhh / sh)));
}

// How far the colour is off, compared with the same wall in front of plastic of its own colour. 0 if the TD is not known.
inline double tint(const Plastic &front, const Rgb &behind, double thickness, double scale = FRONT_SCALE)
{
    return front.known() ? delta_e(to_lab(front.colour), to_lab(seen(front, behind, thickness, scale))) : 0.;
}

inline bool worth_a_hint(const Plastic &front, const Rgb &behind, double thickness)
{
    return front.known() && std::isfinite(thickness) && thickness > 0. &&
           tint(front, behind, thickness) >= HINT_DE && tint(front, behind, thickness, SURE_SCALE) >= SURE_DE;
}

// How many steps (walls, layers) of `step` mm on top of `first` mm keep the hint away. At most `most`.
inline int steps_to_hide(const Plastic &front, const Rgb &behind, double first, double step, int most)
{
    int n = 1;
    while (n < most && step > 0. && worth_a_hint(front, behind, first + (n - 1) * step))
        ++n;
    return n;
}

// A plain word for a colour, for the text of a hint.
inline const char *colour_word(const Rgb &c)
{
    const std::array<double, 3> lab = to_lab(c);
    const double chroma = std::hypot(lab[1], lab[2]);
    if (chroma < 12.)
        return lab[0] > 85. ? "white" : lab[0] < 25. ? "black" : "gray";
    double h = std::atan2(lab[2], lab[1]) * 180. / PI;
    if (h < 0.)
        h += 360.;
    if (h < 20. || h >= 345.)
        return lab[0] > 70. ? "pink" : h >= 345. ? "magenta" : "red";
    if (h < 45.)
        return lab[0] > 75. ? "pink" : "red";
    if (h < 78.)
        return lab[0] < 50. ? "brown" : "orange";
    if (h < 112.)
        return "yellow";
    if (h < 190.)
        return "green";
    if (h < 255.)
        return "cyan";
    if (h < 295.)
        return "blue";
    return h < 325. ? "purple" : "magenta";
}

// One place of a print where another filament lies behind the visible one.
enum class Kind { Infill, Top, Bottom }; // infill behind the walls; what lies below a top face; what lies above a bottom face
struct Look
{
    Kind         kind   = Kind::Infill;
    unsigned int front  = 0;  // filaments, 1-based
    unsigned int behind = 0;
    double       depth  = 0.; // mm of the front filament
    double       area   = 0.; // mm2
};

// The hints for these places: at most one of a kind, the one with the most tinted area. `plastics` by filament, 0-based.
inline std::vector<Look> choose(const std::vector<Look> &looks, const std::vector<Plastic> &plastics)
{
    std::map<std::tuple<Kind, unsigned int, unsigned int>, Look> sums; // depth: the average by area
    for (const Look &look : looks) {
        if (look.front == look.behind || look.front < 1 || look.behind < 1 || look.front > plastics.size() || look.behind > plastics.size() ||
            !(look.area > 0.) || !worth_a_hint(plastics[look.front - 1], plastics[look.behind - 1].colour, look.depth))
            continue;
        const auto [it, added] = sums.try_emplace({look.kind, look.front, look.behind}, look);
        if (!added) {
            Look &sum = it->second;
            sum.depth = (sum.depth * sum.area + look.depth * look.area) / (sum.area + look.area);
            sum.area += look.area;
        }
    }
    std::vector<Look> out;
    for (const Kind kind : {Kind::Infill, Kind::Top, Kind::Bottom}) {
        const Look *best = nullptr;
        double      most = 0.;
        for (const auto &[key, sum] : sums) {
            const double weight = sum.area * tint(plastics[sum.front - 1], plastics[sum.behind - 1].colour, sum.depth);
            if (sum.kind == kind && sum.area >= MIN_AREA && weight > most) {
                best = &sum;
                most = weight;
            }
        }
        if (best != nullptr)
            out.push_back(*best);
    }
    return out;
}

} // namespace ShowThrough
} // namespace Slic3r
