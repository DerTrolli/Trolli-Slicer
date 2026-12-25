// Trolli Slicer: the mixing model for the pictures of gradients meets the pure colours at both ends.
// From OrcaSlicer-FullSpectrum 64bed1d07 (tests/libslic3r/test_mixed_filament_color_golden.cpp), AGPL-3.0.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/filament_mixer.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <random>
#include <vector>

namespace {

using Color = std::array<unsigned char, 3>;

Color anchored_mix(const Color &a, const Color &b, float t)
{
    Color result{};
    Slic3r::filament_mixer_lerp_anchored(a[0], a[1], a[2], b[0], b[1], b[2], t, &result[0], &result[1], &result[2]);
    return result;
}

} // namespace

TEST_CASE("The anchored mix meets both pure colours", "[mixed_filament][Gradient]")
{
    std::vector<Color> colors;
    for (int r : {0, 128, 255})
        for (int g : {0, 128, 255})
            for (int b : {0, 128, 255})
                colors.push_back(Color{(unsigned char) r, (unsigned char) g, (unsigned char) b});
    std::mt19937 rng(17092026);
    for (int i = 0; i < 100; ++i)
        colors.push_back(Color{(unsigned char) (rng() & 255), (unsigned char) (rng() & 255), (unsigned char) (rng() & 255)});

    int wrong = 0;
    for (const Color &a : colors)
        for (const Color &b : colors) {
            wrong += anchored_mix(a, b, -1.f) != a || anchored_mix(a, b, 0.f) != a || anchored_mix(a, b, .00001f) != a;
            wrong += anchored_mix(a, b, 2.f) != b || anchored_mix(a, b, 1.f) != b || anchored_mix(a, b, .99999f) != b;
        }
    for (const Color &a : colors)
        for (float t : {.01f, .25f, .5f, .75f, .99f})
            wrong += anchored_mix(a, a, t) != a;
    CHECK(wrong == 0);
}

TEST_CASE("The anchored mix has no pink fringe from green to white", "[mixed_filament][Gradient]")
{
    const Color green{0, 255, 0}, white{255, 255, 255};
    Color       previous = green;
    for (int percent = 1; percent <= 100; ++percent) {
        const Color result = anchored_mix(green, white, percent / 100.f);
        CHECK(result[1] >= result[0]);
        CHECK(result[1] >= result[2]);
        for (int c = 0; c < 3; ++c)
            CHECK(std::abs(int(result[c]) - int(previous[c])) <= 4);
        previous = result;
    }
}

TEST_CASE("The anchored mix still mixes like pigments, and the plain one is unchanged", "[mixed_filament][Gradient]")
{
    const Color expected{73, 143, 52}; // blue + yellow = green, not the gray of an RGB mix
    CHECK(anchored_mix(Color{0, 33, 133}, Color{252, 211, 0}, .5f) == expected);

    Color plain{};
    Slic3r::filament_mixer_lerp(0, 33, 133, 252, 211, 0, .5f, &plain[0], &plain[1], &plain[2]);
    const Color documented{47, 141, 56};
    CHECK(plain == documented);
}
