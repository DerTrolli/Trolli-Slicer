// Trolli Slicer: when a filament that shines through is worth a hint.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/ShowThrough.hpp"

#include <limits>

using namespace Slic3r::ShowThrough;


static Plastic plastic(const char *hex, double td)
{
    Plastic out;
    REQUIRE(parse_colour(hex, out.colour));
    out.td = td;
    return out;
}

TEST_CASE("Show-through: color difference", "[ShowThrough]")
{
    // pairs of the CIEDE2000 paper (Sharma, Wu, Dalal 2005)
    CHECK(std::abs(delta_e({50, 2.6772, -79.7751}, {50, 0, -82.7485}) - 2.0425) < 1e-4);
    CHECK(std::abs(delta_e({50, 2.5, 0}, {73, 25, -18}) - 27.1492) < 1e-4);
    CHECK(std::abs(delta_e({2.0776, 0.0795, -1.1350}, {0.9033, -0.0636, -0.5514}) - 0.9082) < 1e-4);
    CHECK(std::abs(delta_e({50, -1, 2}, {50, 0, 0}) - 2.3669) < 1e-4);
}

TEST_CASE("Show-through: hints only where it can be seen", "[ShowThrough]")
{
    const Plastic yellow = plastic("#FAE727", 9.5), cyan = plastic("#00C3FF", 5.5), white = plastic("#F5F4F2", 6.5);
    const Plastic gray = plastic("#9199A4", 8.8), magenta = plastic("#F54399", 5.5);
    // cyan infill behind two yellow walls was seen on a print, a third wall hides it
    CHECK(worth_a_hint(yellow, cyan.colour, 0.84));
    CHECK(steps_to_hide(yellow, cyan.colour, 0.42, 0.42, 6) == 3);
    CHECK(worth_a_hint(gray, magenta.colour, 0.84));
    CHECK(! worth_a_hint(yellow, cyan.colour, 1.26));
    CHECK(! worth_a_hint(yellow, white.colour, 0.84));
    CHECK(! worth_a_hint(gray, white.colour, 0.84));
    CHECK(! worth_a_hint(cyan, yellow.colour, 0.8));
    CHECK(! worth_a_hint(yellow, yellow.colour, 0.2));
    // nothing without a transmission distance, and nothing for nonsense
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    for (const double td : {0., -1., nan, inf})
        CHECK(! worth_a_hint(plastic("#FAE727", td), cyan.colour, 0.84));
    for (const double thickness : {0., -1., nan})
        CHECK(! worth_a_hint(yellow, cyan.colour, thickness));
    Rgb rgb;
    for (const char *text : {"", "#", "FAE727", "#FAE72", "#FAE72G", "yellow!"})
        CHECK(! parse_colour(text, rgb));
}

TEST_CASE("Show-through: one hint of a kind", "[ShowThrough]")
{
    const std::vector<Plastic> plastics{plastic("#FAE727", 9.5), plastic("#00C3FF", 5.5), plastic("#F54399", 5.5)};
    CHECK(choose({}, plastics).empty());
    CHECK(choose({{Kind::Infill, 1, 2, 0.84, 50.}}, plastics).empty());   // too small
    CHECK(choose({{Kind::Infill, 1, 2, 0.84, 60.}, {Kind::Infill, 1, 2, 0.84, 60.}}, plastics).size() == 1);
    CHECK(choose({{Kind::Infill, 1, 1, 0.84, 500.}, {Kind::Infill, 0, 2, 0.84, 500.}, {Kind::Infill, 1, 9, 0.84, 500.}}, plastics).empty());
    const auto two = choose({{Kind::Top, 1, 2, 0.6, 200.}, {Kind::Top, 1, 3, 0.6, 2000.}, {Kind::Infill, 1, 2, 0.84, 300.}}, plastics);
    REQUIRE(two.size() == 2);
    CHECK(two[0].kind == Kind::Infill);
    CHECK(two[1].behind == 3u);
}
