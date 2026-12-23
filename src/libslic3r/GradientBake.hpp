// Trolli Slicer: colour ramps that are baked into multi-material paint.
//
// A ramp is a list of physical filaments (2 or more). Between two neighbouring stops there are STEPS-1 in-between
// colours, each a mixed filament that alternates the two stops over the layers ("ladder" rows). The paint tool works
// out, for every painted triangle, which step belongs at its position, so the gradient is part of the model surface
// and stays with it when the model is rotated.
//
// This header only uses the standard library so the maths can be tested on its own (trolli/tools/tests).
#ifndef slic3r_GradientBake_hpp_
#define slic3r_GradientBake_hpp_

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace Slic3r {
namespace GradientBake {

// In-between steps per pair of stops: 8 gives colour B shares of 1/8, 2/8, ... 7/8 and pure colours at both ends.
constexpr int STEPS = 8;

// MixedFilament::ui_mode of the rows that belong to the ladder. The slicer counts their layer pattern from the bottom
// of the object (not from the start of each painted patch), otherwise short bands would not print their share.
constexpr int LADDER_UI_MODE = 4;

// Ladder step k prints colour B on layer j when THRESHOLD[j % STEPS] < k. Because all steps share one order, the
// patterns are nested: a layer that prints B at step k also prints B at every higher step, so a ramp that runs
// sideways gives one clean edge per layer and neighbouring layers average out.
constexpr std::array<int, STEPS> THRESHOLD = {0, 4, 2, 6, 1, 5, 3, 7};

// Manual layer pattern of ladder step k (1 .. STEPS-1); '1' is the row's first component, '2' its second.
inline std::string ladder_pattern(int k)
{
    std::string p;
    for (int t : THRESHOLD)
        p.push_back(t < k ? '2' : '1');
    return p;
}

struct Ramp {
    std::vector<unsigned int> stops;           // physical filament ids, 1-based, in ramp order
    double                    period_mm = 0.0; // > 0: repeat every period_mm, running back into the first stop

    bool valid() const
    {
        if (stops.size() < 2)
            return false;
        for (size_t i = 0; i + 1 < stops.size(); ++i)
            if (stops[i] == stops[i + 1])
                return false;
        // a repeating ramp also blends the last stop into the first one
        return !(period_mm > 0.0 && stops.size() > 2 && stops.front() == stops.back());
    }
    bool repeating() const { return period_mm > 0.0; }
    // number of blends between neighbouring stops in one run of the ramp
    int segments() const { return int(stops.size()) - (repeating() ? 0 : 1); }
};

// Colour at one place of a ramp: k/STEPS of filament b, the rest filament a. a < b always.
struct Step {
    unsigned int a = 0;
    unsigned int b = 0;
    int          k = 0;

    bool         is_pure() const { return k <= 0 || k >= STEPS; }
    unsigned int pure_filament() const { return k <= 0 ? a : b; }
    bool         operator==(const Step &o) const { return a == o.a && b == o.b && k == o.k; }
};

// Position s along the ramp direction, in mm, to a whole-numbered bin. s0 is where the ramp starts; s1 is where a
// non-repeating ramp ends (ignored when repeating). bin() never decreases as s grows, so a triangle whose lowest and
// highest points fall into the same bin has one colour everywhere.
inline long long bin(const Ramp &ramp, double s, double s0, double s1)
{
    const int total = ramp.segments() * STEPS; // steps in one run
    double    pos;
    if (ramp.repeating())
        pos = (s - s0) / ramp.period_mm * total;
    else {
        if (!(s1 - s0 > 1e-9))
            return 0;
        pos = std::min(std::max((s - s0) / (s1 - s0), 0.0), 1.0) * total;
    }
    return static_cast<long long>(std::floor(pos + 0.5));
}

inline Step step_of_bin(const Ramp &ramp, long long b)
{
    const int total = ramp.segments() * STEPS;
    int       index = ramp.repeating() ? int(((b % total) + total) % total) : int(std::min<long long>(std::max<long long>(b, 0), total));
    int       segment = index / STEPS;
    int       k       = index % STEPS;
    if (segment >= ramp.segments()) { // the very end of a non-repeating ramp
        segment = ramp.segments() - 1;
        k       = STEPS;
    }
    const unsigned int from = ramp.stops[size_t(segment)];
    const unsigned int to   = ramp.stops[(size_t(segment) + 1) % ramp.stops.size()];
    Step step;
    step.a = std::min(from, to);
    step.b = std::max(from, to);
    step.k = from < to ? k : STEPS - k;
    return step;
}

// Pairs of filaments that need ladder rows for this ramp, each once, smaller id first.
inline std::vector<std::pair<unsigned int, unsigned int>> ladder_pairs(const Ramp &ramp)
{
    std::vector<std::pair<unsigned int, unsigned int>> pairs;
    for (int i = 0; ramp.valid() && i < ramp.segments(); ++i) {
        const unsigned int from = ramp.stops[size_t(i)];
        const unsigned int to   = ramp.stops[(size_t(i) + 1) % ramp.stops.size()];
        const std::pair<unsigned int, unsigned int> p{std::min(from, to), std::max(from, to)};
        if (std::find(pairs.begin(), pairs.end(), p) == pairs.end())
            pairs.push_back(p);
    }
    return pairs;
}

} // namespace GradientBake
} // namespace Slic3r

#endif
