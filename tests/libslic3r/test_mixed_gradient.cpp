// Trolli Slicer: gradients with more than two filaments, and on thin layers.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/MixedGradient.hpp"

#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace Slic3r;

TEST_CASE("Multi-stop gradient: only neighbouring colours mix", "[MixedGradient]")
{
    const std::vector<unsigned int> ids{ 3, 1, 4 };

    MixedGradient::Sample s = MixedGradient::sample(ids, 0.);
    REQUIRE(s.lower == 3);
    REQUIRE(s.upper == 1);
    REQUIRE(s.share_upper < 0.001);

    s = MixedGradient::sample(ids, 0.25); // middle of the first stretch
    REQUIRE(s.lower == 3);
    REQUIRE(s.upper == 1);
    REQUIRE(std::abs(s.share_upper - 0.5) < 0.001);

    s = MixedGradient::sample(ids, 0.5); // the middle colour is pure
    REQUIRE(s.lower == 1);
    REQUIRE(s.upper == 1);

    s = MixedGradient::sample(ids, 0.75);
    REQUIRE(s.lower == 1);
    REQUIRE(s.upper == 4);
    REQUIRE(std::abs(s.share_upper - 0.5) < 0.001);

    s = MixedGradient::sample(ids, 1.);
    REQUIRE(s.upper == 4);
    REQUIRE(s.share_upper > 0.999);
}

TEST_CASE("Multi-stop gradient: the upper share never falls within one stretch", "[MixedGradient]")
{
    const std::vector<unsigned int> ids{ 1, 2, 3, 4 };
    MixedGradient::Sample           before = MixedGradient::sample(ids, 0.);
    for (int i = 1; i <= 1000; ++i) {
        const MixedGradient::Sample s = MixedGradient::sample(ids, i / 1000.);
        REQUIRE(s.lower >= before.lower);
        if (s.lower == before.lower && s.upper == before.upper)
            REQUIRE(s.share_upper >= before.share_upper - 1e-9);
        before = s;
    }
    REQUIRE(before.upper == 4);
}

TEST_CASE("Thin layers: which layer heights cannot be split", "[MixedGradient]")
{
    REQUIRE(MixedGradient::too_thin_to_split(0.08, 0.04));
    REQUIRE(MixedGradient::too_thin_to_split(0.10, 0.04));
    REQUIRE_FALSE(MixedGradient::too_thin_to_split(0.12, 0.04));
    REQUIRE_FALSE(MixedGradient::too_thin_to_split(0.20, 0.04));
}

TEST_CASE("Thin layers: whole layers follow the share", "[MixedGradient]")
{
    // a gradient from 80 % down to 20 % of the first colour over 300 layers
    const int layers = 300;
    double    balance = 0.;
    int       first_low = 0, first_high = 0, first_all = 0;
    for (int i = 0; i < layers; ++i) {
        const double t     = (2. * i + 1.) / (2. * layers);
        const bool   first = MixedGradient::pick_first(MixedGradient::two_colour_share(0.8, 0.2, t), balance);
        first_all += first;
        if (i < 100)
            first_low += first;
        if (i >= 200)
            first_high += first;
    }
    REQUIRE(std::abs(first_all - 150) <= 1);
    REQUIRE(std::abs(first_low - 70) <= 1);
    REQUIRE(std::abs(first_high - 30) <= 1);

    balance = 0.;
    for (int i = 0; i < 10; ++i)
        REQUIRE(MixedGradient::pick_first(1., balance));
    balance = 0.;
    for (int i = 0; i < 10; ++i)
        REQUIRE_FALSE(MixedGradient::pick_first(0., balance));
}

TEST_CASE("Gradient lock: directions survive writing and reading", "[MixedGradient]")
{
    REQUIRE(MixedGradient::parse_anchors("").empty());
    REQUIRE(MixedGradient::format_anchors({}).empty());

    const MixedGradient::Anchors anchors{ { 5, { 0., 0., 1. } }, { 12, { 0.577350269, -0.577350269, 0.577350269 } } };
    const std::string            text = MixedGradient::format_anchors(anchors);
    REQUIRE(text == "5:0,0,1;12:0.577350269,-0.577350269,0.577350269");
    REQUIRE(MixedGradient::parse_anchors(text) == anchors);
    REQUIRE(MixedGradient::parse_anchors(text + ";") == anchors);

    // what was read is written again unchanged, otherwise every look at a project would change it
    for (int i = 0; i < 1000; ++i) {
        const double                 a = 0.0137 * i, b = 0.0291 * i;
        const MixedGradient::Anchors any{ { 7, { std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b) } } };
        const std::string            once = MixedGradient::format_anchors(any);
        const MixedGradient::Anchors read = MixedGradient::parse_anchors(once);
        REQUIRE(read.size() == 1);
        for (int axis = 0; axis < 3; ++axis)
            REQUIRE(std::abs(read.at(7)[axis] - any.at(7)[axis]) < 1e-8);
        REQUIRE(MixedGradient::format_anchors(read) == once);
    }
}

TEST_CASE("Gradient lock: damaged entries are skipped, the others stay", "[MixedGradient]")
{
    REQUIRE(MixedGradient::parse_anchors("nonsense").empty());
    REQUIRE(MixedGradient::parse_anchors(";;").empty());
    REQUIRE(MixedGradient::parse_anchors("5:0,0").empty());
    REQUIRE(MixedGradient::parse_anchors("5;0,0,1").empty());
    REQUIRE(MixedGradient::parse_anchors("5:0,0,0").empty()); // no direction
    REQUIRE(MixedGradient::parse_anchors("0:0,0,1").empty());
    REQUIRE(MixedGradient::parse_anchors("-2:0,0,1").empty());

    const MixedGradient::Anchors read = MixedGradient::parse_anchors("5:0,x,1;6:0,1,0;7:");
    REQUIRE(read.size() == 1);
    REQUIRE(read.count(6) == 1);
    REQUIRE(read.at(6)[1] == 1.);
}

namespace {

// 50 mm of gradient along x, a 0.2 mm layer, passes of 0.04 to 0.16 mm
MixedGradient::PassSurface make_surface(int colours)
{
    MixedGradient::PassSurface surface;
    surface.gx      = 1. / 50.;
    surface.colours = colours;
    surface.z0      = 3.;
    surface.height  = 0.2;
    surface.min_h   = 0.04;
    surface.max_h   = 0.16;
    return surface;
}

// share of every stop at gradient position t, from the pass share and the filament pair of the segment
std::array<double, 4> stop_shares(const MixedGradient::PassSurface &surface, int segment, double t)
{
    std::array<double, 4> shares{};
    const auto [lower, upper] = MixedGradient::segment_filaments(segment);
    shares[lower] += surface.bottom_share(t);
    shares[upper] += 1. - surface.bottom_share(t);
    return shares;
}

} // namespace

TEST_CASE("Tilted passes: continuous and within the limits", "[MixedGradient]")
{
    for (int colours = 2; colours <= 4; ++colours) {
        const MixedGradient::PassSurface surface = make_surface(colours);
        const int                        steps   = 6000; // hits the segment borders of 3 and 4 colours exactly
        // the steepest slope is one full layer height per segment
        const double largest_step = surface.height * double(colours - 1) / steps + 1e-9;
        double       before       = surface.bottom_height(0., 0.);
        for (int i = -100; i <= steps + 100; ++i) { // also beyond both ends of the gradient
            const double x      = 50. * i / steps;
            const double bottom = surface.bottom_height(x, 17.);
            REQUIRE(bottom >= surface.min_h - 1e-9);
            REQUIRE(bottom <= surface.max_h + 1e-9);
            REQUIRE(surface.height - bottom >= surface.min_h - 1e-9);
            REQUIRE(surface.height - bottom <= surface.max_h + 1e-9);
            REQUIRE(std::abs(bottom - before) <= largest_step);
            before = bottom;
        }
    }
}

TEST_CASE("Tilted passes: both ends of the gradient", "[MixedGradient]")
{
    // two filaments: the upper pass goes from 80 % to 20 % of the layer
    const MixedGradient::PassSurface two = make_surface(2);
    REQUIRE(std::abs(two.bottom_height(0., 0.) - 0.04) < 1e-9);
    REQUIRE(std::abs(two.bottom_height(25., 0.) - 0.10) < 1e-9);
    REQUIRE(std::abs(two.bottom_height(50., 0.) - 0.16) < 1e-9);

    // the other way round
    MixedGradient::PassSurface reversed = two;
    std::swap(reversed.start, reversed.end);
    REQUIRE(std::abs(reversed.bottom_height(0., 0.) - 0.16) < 1e-9);
    REQUIRE(std::abs(reversed.bottom_height(50., 0.) - 0.04) < 1e-9);

    // three and four: the first and the last stop are as pure as the pass limits allow
    for (int colours = 3; colours <= 4; ++colours) {
        const MixedGradient::PassSurface surface = make_surface(colours);
        REQUIRE(std::abs(stop_shares(surface, 0, 0.)[0] - 1.) < 1e-9);
        REQUIRE(std::abs(stop_shares(surface, colours - 2, 1.)[colours - 1] - 1.) < 1e-9);
        REQUIRE(std::abs(surface.bottom_height(0., 0.) - 0.04) < 1e-9); // stop 0 is the upper pass
        const bool last_is_lower = MixedGradient::segment_filaments(colours - 2).first == colours - 1;
        REQUIRE(std::abs(surface.bottom_height(50., 0.) - (last_is_lower ? 0.16 : 0.04)) < 1e-9);
    }
}

TEST_CASE("Tilted passes: a layer too thick for two passes is split evenly", "[MixedGradient]")
{
    for (int colours = 2; colours <= 4; ++colours) {
        MixedGradient::PassSurface surface = make_surface(colours);
        surface.height = 0.36; // more than twice the 0.16 mm limit
        for (int i = 0; i <= 50; ++i)
            REQUIRE(std::abs(surface.bottom_height(double(i), 0.) - 0.18) < 1e-9);
        // exactly two full passes still fit
        surface.height = 0.32;
        for (int i = 0; i <= 50; ++i)
            REQUIRE(std::abs(surface.bottom_height(double(i), 0.) - 0.16) < 1e-9);
        // without an upper limit only the lower one counts
        surface.height = 0.36;
        surface.max_h  = 0.;
        REQUIRE(std::abs(surface.bottom_height(colours == 2 ? -1. : 0., 0.) - (colours == 2 ? 0.2 * 0.36 : 0.04)) < 1e-9);
    }
}

TEST_CASE("Filament pairs: neighbours only, and every stop fades continuously", "[MixedGradient]")
{
    REQUIRE(MixedGradient::segment_filaments(0) == std::make_pair(1, 0));
    REQUIRE(MixedGradient::segment_filaments(1) == std::make_pair(1, 2));
    REQUIRE(MixedGradient::segment_filaments(2) == std::make_pair(3, 2));

    for (int colours = 3; colours <= 4; ++colours) {
        const MixedGradient::PassSurface surface = make_surface(colours);
        // the shared stop is printed by the same pass on both sides of a border, and it is pure there
        for (int border = 1; border + 1 < colours; ++border) {
            const double                t      = double(border) / double(colours - 1);
            const std::array<double, 4> before = stop_shares(surface, border - 1, t - 1e-7);
            const std::array<double, 4> after  = stop_shares(surface, border, t + 1e-7);
            for (int stop = 0; stop < 4; ++stop)
                REQUIRE(std::abs(before[stop] - after[stop]) < 1e-5);
            REQUIRE(before[border] > 1. - 1e-5);
        }
        // half way through a segment both neighbours have the same share
        for (int segment = 0; segment + 1 < colours; ++segment) {
            const std::array<double, 4> middle = stop_shares(surface, segment, (segment + 0.5) / double(colours - 1));
            REQUIRE(std::abs(middle[segment] - 0.5) < 1e-9);
            REQUIRE(std::abs(middle[segment + 1] - 0.5) < 1e-9);
        }
    }
}
