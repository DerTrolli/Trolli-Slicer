// Stand-alone checks of the ramp maths:  g++ -std=c++17 -I ../../../src test_gradient_bake.cpp -o /tmp/t && /tmp/t
#include "libslic3r/GradientBake.hpp"

#include <cstdio>
#include <cstdlib>
#include <utility>

using namespace Slic3r::GradientBake;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

int main()
{
    // ladder patterns: exactly k of STEPS layers are colour B, and patterns are nested
    for (int k = 1; k < STEPS; ++k) {
        const std::string p = ladder_pattern(k);
        CHECK(int(p.size()) == STEPS);
        CHECK(std::count(p.begin(), p.end(), '2') == k);
        if (k > 1) {
            const std::string q = ladder_pattern(k - 1);
            for (int j = 0; j < STEPS; ++j)
                CHECK(!(q[j] == '2' && p[j] != '2'));
        }
    }
    // one ramp red(1) -> blue(2) over 10 mm: pure ends, rising share
    Ramp r;
    r.stops = {1, 2};
    CHECK(r.valid() && r.segments() == 1);
    Step s0 = step_of_bin(r, bin(r, 0.0, 0.0, 10.0));
    Step s1 = step_of_bin(r, bin(r, 10.0, 0.0, 10.0));
    Step sm = step_of_bin(r, bin(r, 5.0, 0.0, 10.0));
    CHECK(s0.is_pure() && s0.pure_filament() == 1);
    CHECK(s1.is_pure() && s1.pure_filament() == 2);
    CHECK(!sm.is_pure() && sm.a == 1 && sm.b == 2 && sm.k == 4);
    CHECK(step_of_bin(r, bin(r, -3.0, 0.0, 10.0)).pure_filament() == 1);
    CHECK(step_of_bin(r, bin(r, 30.0, 0.0, 10.0)).pure_filament() == 2);
    // reversed direction: the share is counted for the larger id
    Ramp rr;
    rr.stops = {2, 1};
    CHECK(step_of_bin(rr, bin(rr, 0.0, 0.0, 10.0)).pure_filament() == 2);
    Step q = step_of_bin(rr, bin(rr, 2.5, 0.0, 10.0));
    CHECK(q.a == 1 && q.b == 2 && q.k == 6);
    // three colours: the middle stop is reached in the middle
    Ramp t;
    t.stops = {3, 1, 4};
    CHECK(t.valid() && t.segments() == 2);
    Step mid = step_of_bin(t, bin(t, 5.0, 0.0, 10.0));
    CHECK(mid.is_pure() && mid.pure_filament() == 1);
    CHECK(step_of_bin(t, bin(t, 0.0, 0.0, 10.0)).pure_filament() == 3);
    CHECK(step_of_bin(t, bin(t, 10.0, 0.0, 10.0)).pure_filament() == 4);
    CHECK(ladder_pairs(t).size() == 2);
    // repeating blue-red-blue every 10 mm
    Ramp c;
    c.stops     = {1, 2};
    c.period_mm = 10.0;
    CHECK(c.valid() && c.segments() == 2);
    for (double z : {0.0, 10.0, 20.0, 70.0, -10.0})
        CHECK(step_of_bin(c, bin(c, z, 0.0, 0.0)).pure_filament() == 1);
    for (double z : {5.0, 15.0, -5.0})
        CHECK(step_of_bin(c, bin(c, z, 0.0, 0.0)).pure_filament() == 2);
    CHECK(step_of_bin(c, bin(c, 2.5, 0.0, 0.0)) == step_of_bin(c, bin(c, 7.5, 0.0, 0.0)));
    CHECK(ladder_pairs(c).size() == 1);
    // bin() never decreases
    long long last = bin(c, -20.0, 0.0, 0.0);
    for (double z = -20.0; z < 20.0; z += 0.013) {
        const long long b = bin(c, z, 0.0, 0.0);
        CHECK(b >= last);
        last = b;
    }
    // degenerate range and invalid ramps
    CHECK(bin(r, 3.0, 3.0, 3.0) == 0);
    Ramp bad;
    bad.stops = {1};
    CHECK(!bad.valid());
    bad.stops = {1, 1};
    CHECK(!bad.valid());
    bad.stops     = {1, 2, 1};
    bad.period_mm = 4.0;
    CHECK(!bad.valid());

    std::printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
