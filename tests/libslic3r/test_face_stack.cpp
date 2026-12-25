// Trolli Slicer: the order of the layers under a gradient face.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/FaceStack.hpp"
#include "libslic3r/MixedGradient.hpp"

#include <string>

using namespace Slic3r;

struct Filament
{
    const char *hex;
    double      td;
};
static const Filament cyan{"#08ABFB", 5.5}, magenta{"#D93B90", 5.5}, yellow{"#F9ED3D", 9.5};

static FaceStack::Table table_of(const Filament &a, const Filament &b, double in_turn, bool one_place = false, int layers = 4, double shortest = 0.)
{
    ShowThrough::Rgb first, second;
    REQUIRE(ShowThrough::parse_colour(a.hex, first));
    REQUIRE(ShowThrough::parse_colour(b.hex, second));
    const auto strengths = MixedGradient::strengths_of({a.td, b.td});
    return FaceStack::make_table(first, a.td, second, b.td, 0.2, layers, in_turn, shortest, one_place,
                                 [&](double seen) { return MixedGradient::printed_share(seen, strengths[0], strengths[1]); });
}

// The visible layer first: a and b, ~ for lines in turn
static std::string stack(const FaceStack::Table &table, double seen)
{
    std::string out;
    for (int depth = 0; depth < table.layers; ++depth) {
        const bool even = table.second(seen, depth, 0), odd = table.second(seen, depth, 1);
        out += even != odd ? '~' : even ? 'b' : 'a';
    }
    return out;
}

TEST_CASE("Face stack: straight edges", "[FaceStack]")
{
    const FaceStack::Table cm = table_of(cyan, magenta, 0.);
    CHECK(stack(cm, 0.05) == "aaaa");
    CHECK(stack(cm, 0.30) == "abaa");
    CHECK(stack(cm, 0.60) == "baaa");
    CHECK(stack(cm, 0.80) == "bbaa");
    CHECK(stack(cm, 1.00) == "bbbb");
    CHECK(std::abs(cm.biggest_step - 28.3) < 0.5);
    const FaceStack::Table my = table_of(magenta, yellow, 0.);
    CHECK(stack(my, 0.10) == "abaa");
    CHECK(stack(my, 0.25) == "abbb");
    CHECK(stack(my, 0.40) == "baab");
    CHECK(stack(my, 0.70) == "bbab");
}

TEST_CASE("Face stack: lines in turn make small steps", "[FaceStack]")
{
    for (const auto &[a, b] : {std::pair{cyan, magenta}, std::pair{cyan, yellow}, std::pair{magenta, yellow}}) {
        const FaceStack::Table table = table_of(a, b, 0.56);
        CHECK(table.biggest_step < 15.);
        if (const double straight = table_of(a, b, 0.).biggest_step; straight > 20.)
            CHECK(table.biggest_step < 0.7 * straight);
        // the visible layer: first, in turn over at least 0.56, second
        int in_turn = 0, changes = 0;
        for (int i = 1; i <= FaceStack::PLACES; ++i) {
            in_turn += stack(table, i / 100.)[0] == '~';
            changes += stack(table, i / 100.)[0] != stack(table, (i - 1) / 100.)[0];
        }
        CHECK(changes == 2);
        CHECK(in_turn >= 55);
    }
    // lines in turn are only for the visible layer
    CHECK(stack(table_of(cyan, magenta, 0.56), 0.5).find('~', 1) == std::string::npos);
}

TEST_CASE("Face stack: no order of the layers is narrower than it can be printed", "[FaceStack]")
{
    for (const auto &[a, b] : {std::pair{cyan, magenta}, std::pair{cyan, yellow}, std::pair{magenta, yellow}})
        for (const int shortest : {6, 14, 25})
            for (const double in_turn : {0., 0.56}) {
                const FaceStack::Table table = table_of(a, b, in_turn, false, 4, shortest / 100.);
                CHECK(stack(table, 0.) == "aaaa");
                CHECK(stack(table, 1.) == "bbbb");
                CHECK(table.biggest_step < (in_turn > 0. ? 25. : 35.));
                for (int depth = 0; depth < table.layers; ++depth) {
                    int since = 0, bands = 0; // the pure ends go on in the next segment
                    for (int i = 1; i <= FaceStack::PLACES; ++i)
                        if (stack(table, i / 100.)[size_t(depth)] != stack(table, (i - 1) / 100.)[size_t(depth)]) {
                            CHECK(i - since >= (bands == 0 ? shortest / 2 : shortest));
                            since = i;
                            ++bands;
                        }
                    CHECK((bands == 0 || FaceStack::PLACES + 1 - since >= shortest / 2));
                }
            }
}

TEST_CASE("Face stack: the color of a mix", "[FaceStack]")
{
    ShowThrough::Rgb first, second;
    REQUIRE(ShowThrough::parse_colour(cyan.hex, first));
    REQUIRE(ShowThrough::parse_colour(magenta.hex, second));
    for (const double td : {0.2, 5., 60.}) {
        const FaceStack::Film a(FaceStack::plastic(first, td), 0.2), b(FaceStack::plastic(second, td), 0.2);
        const FaceStack::Rgb  one = FaceStack::mix(a, b, 0.), half = FaceStack::mix(a, b, 0.5), other = FaceStack::mix(a, b, 1.);
        for (size_t i = 0; i < 3; ++i) {
            const double average = 0.5 * (one[i] + other[i]);
            CHECK(half[i] < average + 1e-6);
            CHECK(half[i] > std::min(one[i], other[i]) - 1e-6);
            if (td < 1.) // opaque: only the visible lines count
                CHECK(std::abs(half[i] - average) < 0.01);
        }
    }
}

TEST_CASE("Face stack: a face at one place of the gradient", "[FaceStack]")
{
    const FaceStack::Table plain = table_of(cyan, magenta, 0., true), lines = table_of(cyan, magenta, 1., true);
    for (int i = 0; i <= FaceStack::PLACES; ++i) {
        CHECK(stack(plain, i / 100.).find('~') == std::string::npos);
        if (stack(lines, i / 100.)[0] != '~')
            CHECK(stack(lines, i / 100.) == stack(plain, i / 100.));
    }
    CHECK(stack(lines, 0.48)[0] == '~'); // no stack is close to the colour in the middle
    CHECK(stack(lines, 0.2)[0] == 'a');
    CHECK(stack(lines, 0.8)[0] == 'b');
}

TEST_CASE("Face stack: limits", "[FaceStack]")
{
    CHECK(! table_of({cyan.hex, 0.}, magenta, 0.5).valid());
    CHECK(! table_of(cyan, magenta, 0.5, false, 0).valid());
    CHECK(table_of(cyan, magenta, 0.5, false, 9).layers == FaceStack::MAX_LAYERS);
    for (const int layers : {1, 4, 6})
        for (const bool one_place : {false, true}) {
            const FaceStack::Table table = table_of(yellow, cyan, 0.5, one_place, layers);
            CHECK(stack(table, 0.02) == std::string(size_t(layers), 'a'));
            CHECK(stack(table, 0.98) == std::string(size_t(layers), 'b'));
            CHECK(stack(table, -1.) == stack(table, 0.));
            CHECK(stack(table, 2.) == stack(table, 1.));
        }
    // hardly see-through filaments cannot do without lines, see FacePlan in Fill.cpp
    CHECK(table_of({"#0078BF", 2.}, {"#F7D959", 4.}, 0.).biggest_step > 35.);
}
