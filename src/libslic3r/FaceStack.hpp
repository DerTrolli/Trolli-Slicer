#pragma once

// Trolli Slicer: which filament every solid layer under a visible face of a colour gradient prints in. Plain standard C++, so
// that a test covers it without the slicer (tests/libslic3r/test_face_stack.cpp).
//
// Filaments let light through, so the eye sees the layers of a face together. All lines of a layer that lie at the same place
// of the gradient print in one filament, and the ORDER of the layers makes the colour. Only where the visible layer changes
// its filament its lines print in both filaments in turn: two such lines are 0.8 mm wide together and look like one colour.
//
// The idea (stacks under the surface, fixed to the face, colour and TD decide) is the one of
//   OrcaSlicer-ImageMap, src/libslic3r/TextureMappingContoning.cpp, https://github.com/sentientstardust-dev/OrcaSlicer-ImageMap, AGPL-3.0
//   Kromacut, src/lib/autoPaintModel.ts, https://github.com/vycdev/Kromacut, AGPL-3.0
// The layers are calculated with the formula of Kubelka and Munk. SCATTER is fitted to a photo of yellow over magenta.

#include "ShowThrough.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace Slic3r {
namespace FaceStack {

using ShowThrough::Rgb; // linear light, 0 to 1
using Lab = std::array<double, 3>;

inline constexpr int    MAX_LAYERS = 6;
inline constexpr int    PLACES     = 100;  // a table has PLACES + 1 places from the first filament (0) to the second one
inline constexpr double SCATTER    = 12.;  // scattering per mm = SCATTER / TD
inline constexpr double PURE       = 0.03; // as MixedGradient::PURE_SHARE
// Prices against the squared colour error (CIEDE2000), averaged over all places.
inline constexpr double FLIP_PRICE = 0.3;  // a layer changes its filament
inline constexpr double STEP_PRICE = 0.01; // the square of the visible step (distance in Lab) at a change
inline constexpr double TURN_PRICE = 100.; // the visible lines take turns: only if no stack comes closer than a difference of 10

struct Plastic
{
    Rgb    thick{0., 0., 0.}; // colour of a thick piece
    double scatter = 0.;      // per mm
};

inline Plastic plastic(const Rgb &colour, double td, double strength = 1.)
{
    Plastic p;
    for (size_t i = 0; i < 3; ++i)
        p.thick[i] = 0.1 + 0.85 * colour[i]; // the surface itself always reflects a little
    p.scatter = SCATTER * strength / td;
    return p;
}

inline double ks_of(double r) { return (1. - r) * (1. - r) / (2. * r); }

// A layer of one plastic with a fixed thickness.
struct Film
{
    Rgb a{}, bc{};
    Film(const Plastic &p, double height)
    {
        for (size_t i = 0; i < 3; ++i) {
            a[i] = 1. + ks_of(p.thick[i]);
            const double b = std::sqrt(std::max(a[i] * a[i] - 1., 1e-9));
            bc[i] = b / std::tanh(std::max(b * p.scatter * height, 1e-9));
        }
    }
    Rgb over(const Rgb &below) const
    {
        Rgb out;
        for (size_t i = 0; i < 3; ++i)
            out[i] = (1. - below[i] * (a[i] - bc[i])) / (a[i] - below[i] + bc[i]);
        return out;
    }
};

// Many layers of both plastics in no special order: the mean color of walls and of faces whose lines mix. Of opaque plastics it
// is the average of both colors, of clear ones a real mix. So a planned face has the color of the walls beside it.
inline Rgb mix(const Film &p, const Film &q, double share_q)
{
    Rgb out{0.5, 0.5, 0.5};
    for (int layer = 0; layer < 60; ++layer) {
        const Rgb one = p.over(out), other = q.over(out);
        for (size_t i = 0; i < 3; ++i)
            out[i] = (1. - share_q) * one[i] + share_q * other[i];
    }
    return out;
}

struct Table
{
    static constexpr uint8_t IN_TURN = 0x80;

    int                             layers = 0;
    std::array<uint8_t, PLACES + 1> stacks{};          // bit d: the layer at depth d (0 = the visible one) prints in the second
                                                       // filament; IN_TURN: every second line of the visible one does
    double                          biggest_step = 0.; // colour difference at the hardest border

    bool    valid() const { return layers > 0; }
    uint8_t at(double seen) const { return stacks[size_t(std::lround(std::clamp(seen, 0., 1.) * PLACES))]; }
    // `line`: number of the line, neighbours differ by one
    bool    second(double seen, int depth, long line) const
    {
        const uint8_t stack = this->at(seen);
        return depth == 0 && (stack & IN_TURN) != 0 ? (line & 1) != 0 : ((stack >> depth) & 1) != 0;
    }
};

// colours in linear light, td in mm, height of a layer in mm. printed_share(seen): what has to be printed to look like `seen`.
// `in_turn`: the part of the way from one filament to the other on which the visible lines take turns, 0 = a straight edge.
// It gets longer if the colors need it, as with opaque filaments.
// `shortest`: the part of the way that every order of the layers lasts at least. Narrower areas cannot be printed.
// `one_place`: a face shows one place of the gradient only, so the borders between the places do not matter.
template<class PrintedShare>
Table make_table(const Rgb &colour_a, double td_a, const Rgb &colour_b, double td_b, double height, int layers, double in_turn, double shortest,
                 bool one_place, PrintedShare printed_share)
{
    Table out;
    if (!(td_a > 0.) || !(td_b > 0.) || !(height > 0.) || layers < 1)
        return out;
    layers = std::min(layers, MAX_LAYERS);
    const int count = 1 << (layers - 1); // stacks below the visible layer; bit d - 1 is depth d
    enum Top { First, Second, Turn, Tops };
    const int    keep = std::clamp(int(std::ceil(shortest * PLACES - 1e-6)), 1, PLACES / 3);
    const double ends = std::max(PURE, 0.5 * keep / PLACES); // pure there; the next segment of the gradient adds the other half

    // Colour and squared error of all stacks at all places. The real strength of the scattering is only known roughly, so a stack
    // has to be good for weaker and stronger ones as well.
    const auto index = [count](int place, int top, int below) { return size_t((place * Tops + top) * count + below); };
    std::vector<double> error(size_t((PLACES + 1) * Tops * count), 0.);
    std::vector<Lab>    look(error.size());
    for (const double strength : {0.6, 1.8, 1.}) { // the last one stays in `look`
        const Plastic a = plastic(colour_a, td_a, strength), b = plastic(colour_b, td_b, strength);
        const Film    film_a(a, height), film_b(b, height);
        for (int place = 0; place <= PLACES; ++place) {
            const double x      = double(place) / PLACES;
            const Rgb    target = mix(film_a, film_b, printed_share(x));
            const Lab    wanted = ShowThrough::to_lab(target);
            for (int below = 0; below < count; ++below) {
                Rgb c = target;
                for (int d = layers - 1; d > 0; --d)
                    c = ((below >> (d - 1)) & 1 ? film_b : film_a).over(c);
                const Rgb first = film_a.over(c), second = film_b.over(c);
                Rgb       both;
                for (size_t i = 0; i < 3; ++i)
                    both[i] = 0.5 * (first[i] + second[i]);
                for (int top = 0; top < Tops; ++top) {
                    const size_t i     = index(place, top, below);
                    look[i]            = ShowThrough::to_lab(top == First ? first : top == Second ? second : both);
                    const bool   wrong = (x < ends - 1e-9 && (top != First || below != 0)) || (x > 1. - ends - 1e-9 && (top != Second || below != count - 1));
                    const double e     = ShowThrough::delta_e(look[i], wanted);
                    error[i] += (wrong ? 1e4 : e * e) / 3.;
                }
            }
        }
    }
    const auto code = [](int top, int below) { return uint8_t((below << 1) | (top == Second ? 1 : top == Turn ? Table::IN_TURN : 0)); };
    std::array<int, PLACES + 1> tops{}, belows{};

    if (one_place) {
        for (int place = 0; place <= PLACES; ++place) {
            const auto best = [&](int top) {
                const auto begin = error.begin() + index(place, top, 0);
                return int(std::min_element(begin, begin + count) - begin);
            };
            int top = error[index(place, Second, best(Second))] < error[index(place, First, best(First))] ? Second : First;
            if (in_turn > 0. && error[index(place, Turn, best(Turn))] + TURN_PRICE < error[index(place, top, best(top))])
                top = Turn;
            tops[size_t(place)]   = top;
            belows[size_t(place)] = best(top);
        }
    } else {
        // The visible layer changes once. For every place where it could do that: the best way through the stacks below it.
        double           cheapest = std::numeric_limits<double>::max();
        constexpr double NEVER    = 1e30;
        const auto       at       = [count](int place, int below) { return size_t(place * count + below); };
        std::vector<double> ready(size_t((PLACES + 1) * count)); // cheapest way to here, and this stack may end here
        std::vector<double> enter(ready.size());                 // the same, but this stack begins here
        std::vector<double> stay(ready.size());                  // price of a stack from place 0 on
        std::vector<int>    begin(ready.size()), from(ready.size());
        for (int way = 0; way < (in_turn > 0. ? 5 : 1) * 13; ++way) {
            const int    middle = 20 + way % 13 * 5;
            const double turn = std::clamp(in_turn, 0., 1.) + way / 13 * 0.2;
            const double lo = std::clamp(middle / 100. - 0.5 * turn, ends, std::max(ends, 1. - ends - turn)), hi = std::min(1. - ends, lo + turn);
            std::array<int, PLACES + 1> top;
            for (int place = 0; place <= PLACES; ++place) {
                const double x     = double(place) / PLACES + 1e-9;
                top[size_t(place)] = x < lo ? First : x >= hi ? Second : Turn;
            }
            const auto error_at = [&](int place, int below) {
                const int t = top[size_t(place)];
                return error[index(place, t, below)] + (t == Turn ? TURN_PRICE : 0.);
            };
            const auto step     = [&](int place, int before, int below) { // from the place before
                const Lab &there = look[index(place - 1, top[size_t(place - 1)], before)], &here = look[index(place, top[size_t(place)], below)];
                double     sum   = 0.;
                for (size_t i = 0; i < 3; ++i)
                    sum += (here[i] - there[i]) * (here[i] - there[i]);
                return STEP_PRICE * PLACES * sum;
            };
            for (int below = 0; below < count; ++below) {
                ready[at(0, below)] = error_at(0, below); // place 0 is pure
                enter[at(0, below)] = NEVER;
                stay[at(0, below)]  = 0.;
                begin[at(0, below)] = 0;
            }
            for (int place = 1; place <= PLACES; ++place)
                for (int below = 0; below < count; ++below) {
                    const size_t here = at(place, below), last = at(place - 1, below);
                    enter[here] = NEVER;
                    for (int before = 0; before < count; ++before) {
                        double p = ready[at(place - 1, before)];
                        if (before == below || p >= enter[here])
                            continue;
                        for (int bits = below ^ before; bits != 0; bits &= bits - 1)
                            p += FLIP_PRICE * PLACES;
                        p += step(place, before, below);
                        if (p < enter[here]) {
                            enter[here] = p;
                            from[here]  = before;
                        }
                    }
                    stay[here]  = stay[last] + step(place, below, below) + error_at(place, below);
                    ready[here] = ready[last] + stay[here] - stay[last];
                    begin[here] = begin[last];
                    // A stack that began long enough ago. The last one goes on in the next segment.
                    for (int first = std::max(1, place - keep + 1); first <= (place == PLACES ? place : place - keep + 1); ++first) {
                        const double p = enter[at(first, below)] + error_at(first, below) + stay[here] - stay[at(first, below)];
                        if (p < ready[here]) {
                            ready[here] = p;
                            begin[here] = first;
                        }
                    }
                }
            const auto last = ready.end() - count;
            const auto best = std::min_element(last, ready.end());
            if (*best < cheapest) {
                cheapest = *best;
                tops     = top;
                int below = int(best - last);
                for (int place = PLACES; place >= 0;) {
                    const int first = begin[at(place, below)], before = first > 0 ? from[at(first, below)] : 0;
                    for (; place >= first; --place)
                        belows[size_t(place)] = below;
                    below = before;
                }
            }
        }
    }

    out.layers = layers;
    for (int place = 0; place <= PLACES; ++place) {
        const size_t i = size_t(place);
        out.stacks[i]  = code(tops[i], belows[i]);
        if (place > 0 && out.stacks[i] != out.stacks[i - 1])
            out.biggest_step = std::max(out.biggest_step, ShowThrough::delta_e(look[index(place, tops[i], belows[i])],
                                                                               look[index(place, tops[i - 1], belows[i - 1])]));
    }
    return out;
}

} // namespace FaceStack
} // namespace Slic3r
