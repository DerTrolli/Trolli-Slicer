// Trolli Slicer: colour gradients of 2 to 4 filaments: where which filament belongs, and how the layers print it.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/MixedGradient.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

using namespace Slic3r;

namespace {

MixedGradient::GradientCourse make_course(int colours, double length_mm, bool circular = false, bool repeating = false)
{
    MixedGradient::GradientCourse course;
    course.length_mm = length_mm;
    course.circular  = circular;
    course.repeating = repeating;
    for (int i = 0; i < colours; ++i)
        course.stops.push_back(unsigned(i + 1));
    return course;
}

using Shares = std::array<double, 5>; // by filament id

Shares wanted_shares(const MixedGradient::GradientCourse &course, double s)
{
    Shares       shares{};
    const long   k     = course.segment_at(s);
    const double share = course.share_to(s, k);
    shares[course.from(k)] += 1. - share;
    shares[course.to(k)] += share;
    return shares;
}

Shares printed_shares(const MixedGradient::Cut &cut)
{
    Shares shares{};
    if (cut.whole)
        shares[cut.upper] = 1.;
    else {
        shares[cut.lower] += cut.lower_share;
        shares[cut.upper] += 1. - cut.lower_share;
    }
    return shares;
}

} // namespace

TEST_CASE("Gradient course: pure colours at the right heights", "[MixedGradient]")
{
    // three filaments over 40 mm, starting 5 mm above the bed
    MixedGradient::GradientCourse course = make_course(3, 40.);
    course.origin_mm = 5.;
    REQUIRE(course.segments() == 2);
    REQUIRE(wanted_shares(course, course.s_at(9., 9., 5.))[1] > 0.999);
    REQUIRE(wanted_shares(course, course.s_at(0., 0., 25.))[2] > 0.999);
    REQUIRE(wanted_shares(course, course.s_at(0., 0., 45.))[3] > 0.999);
    // half way between two of them
    const Shares half = wanted_shares(course, course.s_at(0., 0., 15.));
    REQUIRE(std::abs(half[1] - 0.5) < 1e-9);
    REQUIRE(std::abs(half[2] - 0.5) < 1e-9);
    // beyond both ends the colour stays
    REQUIRE(wanted_shares(course, course.s_at(0., 0., -100.))[1] > 0.999);
    REQUIRE(wanted_shares(course, course.s_at(0., 0., 500.))[3] > 0.999);
}

TEST_CASE("Gradient course: circle and repeat", "[MixedGradient]")
{
    // blue at 0, red at 10, blue at 20 mm, and again
    const MixedGradient::GradientCourse two = make_course(2, 20., true, true);
    for (const double z : {0., 20., 40., -20.})
        REQUIRE(wanted_shares(two, two.s_at(0., 0., z))[1] > 0.999);
    for (const double z : {10., 30., -10.})
        REQUIRE(wanted_shares(two, two.s_at(0., 0., z))[2] > 0.999);

    // three filaments: 0, 6.67, 13.33 and back at 20 mm
    const MixedGradient::GradientCourse three = make_course(3, 20., true, true);
    REQUIRE(wanted_shares(three, three.s_at(0., 0., 20. / 3.))[2] > 0.999);
    REQUIRE(wanted_shares(three, three.s_at(0., 0., 40. / 3.))[3] > 0.999);
    REQUIRE(wanted_shares(three, three.s_at(0., 0., 20.))[1] > 0.999);

    // a circle without repeat ends on its first filament and stays there
    const MixedGradient::GradientCourse once = make_course(2, 20., true, false);
    REQUIRE(wanted_shares(once, once.s_at(0., 0., 20.))[1] > 0.999);
    REQUIRE(wanted_shares(once, once.s_at(0., 0., 99.))[1] > 0.999);
}

TEST_CASE("Gradient course: along any direction", "[MixedGradient]")
{
    MixedGradient::GradientCourse course = make_course(2, 10.);
    const double                  r      = std::sqrt(0.5);
    course.dir = {r, 0., r};
    REQUIRE(std::abs(course.s_at(5. * r, 77., 5. * r) - 0.5) < 1e-9);
}

TEST_CASE("Gradient course: neighbours only, and every share changes smoothly", "[MixedGradient]")
{
    for (int colours = 2; colours <= 4; ++colours)
        for (const bool circular : {false, true})
            for (const bool repeating : {false, true}) {
                if (repeating && !circular)
                    continue; // jumps back to the first filament on purpose
                const MixedGradient::GradientCourse course = make_course(colours, 20., circular, repeating);
                Shares                              before = wanted_shares(course, course.s_at(0., 0., -50.));
                for (int i = 1; i <= 100000; ++i) {
                    const Shares now = wanted_shares(course, course.s_at(0., 0., -50. + i * 0.001));
                    double       sum = 0.;
                    for (size_t f = 1; f < now.size(); ++f) {
                        sum += now[f];
                        REQUIRE(std::abs(now[f] - before[f]) < 0.001 * double(colours) / 20. + 1e-9);
                    }
                    REQUIRE(std::abs(sum - 1.) < 1e-9);
                    before = now;
                }
            }
}

TEST_CASE("Gradient course: damaged input gives no crash", "[MixedGradient]")
{
    MixedGradient::GradientCourse course = make_course(2, 10.);
    REQUIRE(course.segment_at(std::nan("")) == 0);
    REQUIRE(course.segment_at(INFINITY) == 0);
    REQUIRE(MixedGradient::sample(course, std::nan("")).first == 1);
    course.stops = {1};
    REQUIRE_FALSE(course.valid());
    REQUIRE(MixedGradient::sample(course, 0.5).first == 0);
    REQUIRE(MixedGradient::cut_at(course, 0.5, 0.2, MixedGradient::PassLimits(0.2, 0.04, 0.16), 0.5).upper == 0);
    course.stops     = {1, 2};
    course.length_mm = 0.;
    REQUIRE_FALSE(course.valid());
}

TEST_CASE("Gradient picture: pure at every colour, neighbours in between", "[MixedGradient]")
{
    const MixedGradient::GradientCourse course = make_course(3, 1.);
    for (const double s : {0., 0.02, 0.98, 1., 1.02, 1.98, 2.})
        REQUIRE(MixedGradient::sample(course, s).first == MixedGradient::sample(course, s).second);
    REQUIRE(MixedGradient::sample(course, 1.).first == 2);
    const MixedGradient::Sample s = MixedGradient::sample(course, 1.25);
    REQUIRE(s.first == 2);
    REQUIRE(s.second == 3);
    REQUIRE(std::abs(s.share_second - 0.25) < 1e-9);

    // a mix saved by an older version: 20 % to 80 %, never pure
    MixedGradient::GradientCourse old = make_course(2, 1.);
    old.share_first = 0.2;
    old.share_last  = 0.8;
    REQUIRE(std::abs(MixedGradient::sample(old, 0.).share_second - 0.2) < 1e-9);
    REQUIRE(std::abs(MixedGradient::sample(old, 1.).share_second - 0.8) < 1e-9);
}

TEST_CASE("Pass limits: which layers can be split, and how far", "[MixedGradient]")
{
    REQUIRE_FALSE(MixedGradient::PassLimits(0.05, 0.04, 0.16).split);
    REQUIRE_FALSE(MixedGradient::PassLimits(0.08, 0.04, 0.16).split);
    REQUIRE_FALSE(MixedGradient::PassLimits(0.10, 0.04, 0.16).split);
    for (const auto &[height, smallest] : std::vector<std::pair<double, double>>{
             {0.12, 0.04}, {0.16, 0.04}, {0.20, 0.04}, {0.24, 0.08}, {0.28, 0.12}, {0.32, 0.16}, {0.36, 0.18}}) {
        const MixedGradient::PassLimits limits(height, 0.04, 0.16);
        REQUIRE(limits.split);
        REQUIRE(std::abs(limits.smallest - smallest) < 1e-9);
    }
    REQUIRE(std::abs(MixedGradient::PassLimits(0.36, 0.04, 0.).smallest - 0.04) < 1e-9); // no upper limit
}

TEST_CASE("Layers: only passes the printer can do, and no pointless ones", "[MixedGradient]")
{
    for (const double height : {0.08, 0.12, 0.16, 0.20, 0.24, 0.28, 0.32}) {
        const MixedGradient::PassLimits limits(height, 0.04, 0.16);
        for (int colours = 2; colours <= 4; ++colours) {
            const MixedGradient::GradientCourse course = make_course(colours, 20., true, true);
            for (size_t layer = 0; layer < 3000; ++layer) {
                const double             s   = course.s_at(0., 0., (double(layer) + 0.5) * height);
                const MixedGradient::Cut cut = MixedGradient::cut_at(course, s, height, limits, MixedGradient::layer_threshold(layer));
                REQUIRE(cut.upper >= 1);
                if (cut.whole) {
                    REQUIRE(cut.main_filament() == cut.upper);
                    continue;
                }
                REQUIRE(limits.split);
                REQUIRE(cut.lower >= 1);
                REQUIRE(cut.lower != cut.upper);
                REQUIRE(cut.lower_share * height >= 0.04 - 1e-9);
                REQUIRE((1. - cut.lower_share) * height >= 0.04 - 1e-9);
                REQUIRE(cut.lower_share * height <= 0.16 + 1e-9);
                REQUIRE((1. - cut.lower_share) * height <= 0.16 + 1e-9);
                REQUIRE(cut.main_filament() == (cut.lower_share > 0.5 ? cut.lower : cut.upper));
            }
        }
    }
}

TEST_CASE("Layers: averaged over 2 mm they print the wanted colour", "[MixedGradient]")
{
    // the limits of the owner's test plan (6.1): no 2 mm step more than 10 points off, 3 on average
    for (const double height : {0.08, 0.12, 0.16, 0.20, 0.24, 0.28})
        for (int colours = 2; colours <= 4; ++colours)
            for (const bool circular : {false, true}) {
                const MixedGradient::GradientCourse course = make_course(colours, 20., circular, circular);
                const MixedGradient::PassLimits     limits(height, 0.04, 0.16);
                const size_t                        window = size_t(std::lround(2. / height));
                const size_t                        layers = size_t(20. / height);
                double                              sum_error = 0., worst = 0.;
                size_t                              count = 0;
                for (size_t first = 0; first + window <= layers; first += window) {
                    Shares wanted{}, printed{};
                    for (size_t layer = first; layer < first + window; ++layer) {
                        const double s = course.s_at(0., 0., (double(layer) + 0.5) * height);
                        const Shares w = wanted_shares(course, s);
                        const Shares p = printed_shares(
                            MixedGradient::cut_at(course, s, height, limits, MixedGradient::layer_threshold(layer)));
                        for (size_t f = 1; f < w.size(); ++f) {
                            wanted[f] += w[f] / double(window);
                            printed[f] += p[f] / double(window);
                        }
                    }
                    for (int f = 1; f <= colours; ++f) {
                        worst = std::max(worst, std::abs(wanted[f] - printed[f]));
                        sum_error += std::abs(wanted[f] - printed[f]);
                        ++count;
                    }
                }
                REQUIRE(worst < 0.10);
                REQUIRE(sum_error / double(count) < 0.03);
            }
}

TEST_CASE("Layers: both ends of a gradient are pure", "[MixedGradient]")
{
    const MixedGradient::GradientCourse course = make_course(2, 27.);
    const MixedGradient::PassLimits     limits(0.2, 0.04, 0.16);
    const auto                          share_of_first = [&](size_t from, size_t to) {
        double sum = 0.;
        for (size_t layer = from; layer < to; ++layer)
            sum += printed_shares(MixedGradient::cut_at(course, course.s_at(0., 0., (double(layer) + 0.5) * 0.2), 0.2, limits,
                                                        MixedGradient::layer_threshold(layer)))[1];
        return sum / double(to - from);
    };
    REQUIRE(share_of_first(0, 10) > 0.9);
    REQUIRE(share_of_first(125, 135) < 0.1);
    REQUIRE(std::abs(share_of_first(62, 73) - 0.5) < 0.05);
}

TEST_CASE("Layers: very short gradients", "[MixedGradient]")
{
    // 1 to 5 layers: every layer has a filament of the gradient, the ends are the right ones
    for (int colours = 2; colours <= 4; ++colours)
        for (int layers = 1; layers <= 5; ++layers) {
            const MixedGradient::GradientCourse course = make_course(colours, 0.2 * layers);
            const MixedGradient::PassLimits     limits(0.2, 0.04, 0.16);
            for (int layer = 0; layer < layers; ++layer) {
                const MixedGradient::Cut cut = MixedGradient::cut_at(course, course.s_at(0., 0., (layer + 0.5) * 0.2), 0.2, limits,
                                                                     MixedGradient::layer_threshold(size_t(layer)));
                REQUIRE(cut.main_filament() >= 1);
                REQUIRE(cut.main_filament() <= unsigned(colours));
            }
        }
}

TEST_CASE("Layers: the pass height does not jump where the filament pair changes", "[MixedGradient]")
{
    // Threshold 0: never a whole layer except in the pure stretch. Three filaments in a circle are the hard case.
    for (int colours = 2; colours <= 4; ++colours) {
        const MixedGradient::GradientCourse course = make_course(colours, 20., true, true);
        const MixedGradient::PassLimits     limits(0.2, 0.04, 0.16);
        for (long border = -7; border <= 7; ++border) {
            const MixedGradient::Cut before = MixedGradient::cut_at(course, double(border) - 0.05, 0.2, limits, 0.);
            const MixedGradient::Cut after  = MixedGradient::cut_at(course, double(border) + 0.05, 0.2, limits, 0.);
            REQUIRE_FALSE(before.whole);
            REQUIRE_FALSE(after.whole);
            REQUIRE(std::abs(before.lower_share - after.lower_share) < 1e-9);
            // the filament of the border is in the same pass on both sides
            const unsigned int shared = course.from(border);
            REQUIRE((before.lower == shared) == (after.lower == shared));
            REQUIRE((before.upper == shared) == (after.upper == shared));
        }
    }
}

TEST_CASE("Tilted passes: the same shares as flat ones, continuous over all segments", "[MixedGradient]")
{
    for (int colours = 2; colours <= 4; ++colours) {
        const MixedGradient::GradientCourse course = make_course(colours, 50., true, true);
        const MixedGradient::PassLimits     limits(0.2, 0.04, 0.16);
        const auto                          surface_at = [&](double x) {
            MixedGradient::GradientCourse lying = course;
            lying.dir = {1., 0., 0.};
            return MixedGradient::PassSurface(lying, 0.1 + 0. * x, 0., 0.2, limits);
        };
        double before = surface_at(-60.).bottom_height(-60., 0.);
        for (int i = -59999; i <= 60000; ++i) {
            const double                     x       = 0.001 * i;
            const MixedGradient::PassSurface surface = surface_at(x);
            const double                     bottom  = surface.bottom_height(x, 17.);
            REQUIRE(bottom >= 0.04 - 1e-9);
            REQUIRE(bottom <= 0.16 + 1e-9);
            REQUIRE(std::abs(bottom - before) <= 0.001 * surface.steepness() + 1e-9);
            before = bottom;
            if (i % 97 == 0) {
                const MixedGradient::Cut cut = MixedGradient::cut_at(course, surface.gx * x, 0.2, limits, 0.);
                if (!cut.whole)
                    REQUIRE(std::abs(cut.lower_share * 0.2 - bottom) < 1e-9);
            }
        }
    }
}

TEST_CASE("Tilted layers: the strips are what each place would print alone", "[MixedGradient]")
{
    for (int colours = 2; colours <= 4; ++colours)
        for (const bool circular : {false, true})
            for (const double height : {0.08, 0.12, 0.2, 0.28})
                for (size_t layer = 0; layer < 12; ++layer) {
                    const MixedGradient::GradientCourse course = make_course(colours, 20., circular, circular);
                    const MixedGradient::PassLimits     limits(height, 0.04, 0.16);
                    const double                        threshold = MixedGradient::layer_threshold(layer);
                    const double lo = -1.3, hi = double(course.segments()) + 2.7;
                    const auto   strips = MixedGradient::cut_layer(course, lo, hi, height, limits, threshold);
                    REQUIRE(!strips.empty());
                    REQUIRE(std::abs(strips.front().from - lo) < 1e-9);
                    REQUIRE(std::abs(strips.back().to - hi) < 1e-9);
                    for (size_t i = 0; i < strips.size(); ++i) {
                        if (i > 0)
                            REQUIRE(std::abs(strips[i].from - strips[i - 1].to) < 1e-9);
                        for (const double t : {0.001, 0.3, 0.7, 0.999}) {
                            const double             s   = strips[i].from + t * (strips[i].to - strips[i].from);
                            const MixedGradient::Cut cut = MixedGradient::cut_at(course, s, height, limits, threshold);
                            REQUIRE(cut.whole == strips[i].cut.whole);
                            REQUIRE(cut.upper == strips[i].cut.upper);
                            REQUIRE(cut.lower == strips[i].cut.lower);
                        }
                    }
                }
    MixedGradient::GradientCourse course = make_course(3, 20., true, true);
    REQUIRE(MixedGradient::cut_layer(course, 1., 1., 0.2, MixedGradient::PassLimits(0.2, 0.04, 0.16), 0.5).empty());
}

TEST_CASE("Tilted passes: a filament goes on in one pass where it is pure", "[MixedGradient]")
{
    size_t lower_strips = 0, upper_strips = 0;
    for (int colours = 2; colours <= 4; ++colours)
        for (const bool circular : {false, true})
            for (const double height : {0.12, 0.2, 0.28})
                for (size_t layer = 0; layer < 12; ++layer) {
                    MixedGradient::GradientCourse course = make_course(colours, 20., circular, circular);
                    course.dir = {1., 0., 0.};
                    const MixedGradient::PassLimits limits(height, 0.04, 0.16);
                    REQUIRE(limits.split);
                    const double threshold = MixedGradient::layer_threshold(layer);
                    const double pure      = MixedGradient::pure_share(height, limits, threshold);
                    const MixedGradient::PassSurface surface(course, 0.1, 0., height, limits, pure);
                    const double lo = -1.3, hi = double(course.segments()) + 2.7;
                    const auto   strips = MixedGradient::cut_layer(course, lo, hi, height, limits, threshold);
                    const auto   x_at   = [&](double s) { return (s - surface.c) / surface.gx; };
                    std::vector<double> steps;
                    surface.append_upper_steps(x_at(lo), 5., x_at(hi), 5., steps);
                    std::sort(steps.begin(), steps.end());
                    std::vector<double> wanted_steps;
                    for (size_t i = 0; i < strips.size(); ++i) {
                        const bool lower = strips[i].cut.whole && MixedGradient::pure_strip_is_lower(course, strips[i]);
                        const bool upper = strips[i].cut.whole && !lower;
                        lower_strips += lower;
                        upper_strips += upper;
                        for (const size_t j : {i - 1, i + 1})
                            if (strips[i].cut.whole && j < strips.size()) {
                                // the pass this filament prints in next door
                                REQUIRE_FALSE(strips[j].cut.whole);
                                REQUIRE((lower ? strips[j].cut.lower : strips[j].cut.upper) == strips[i].cut.upper);
                            }
                        if (upper && i > 0)
                            wanted_steps.push_back((strips[i].from - lo) / (hi - lo));
                        if (upper && i + 1 < strips.size())
                            wanted_steps.push_back((strips[i].to - lo) / (hi - lo));
                        for (const double t : {0.001, 0.3, 0.7, 0.999}) {
                            const double x     = x_at(strips[i].from + t * (strips[i].to - strips[i].from));
                            const double floor = surface.upper_floor(x, 5.);
                            // the lower pass never notices anything of this, it must not dive to the bed
                            REQUIRE(surface.bottom_height(x, 5.) >= limits.smallest - 1e-9);
                            REQUIRE(floor == (upper ? 0. : surface.bottom_height(x, 5.)));
                        }
                    }
                    REQUIRE(steps.size() == wanted_steps.size());
                    for (size_t i = 0; i < steps.size(); ++i)
                        REQUIRE(std::abs(steps[i] - wanted_steps[i]) < 1e-9);
                    // backwards it finds the same places
                    std::vector<double> back;
                    surface.append_upper_steps(x_at(hi), 5., x_at(lo), 5., back);
                    std::sort(back.begin(), back.end());
                    REQUIRE(back.size() == steps.size());
                    for (size_t i = 0; i < back.size(); ++i)
                        REQUIRE(std::abs(1. - back[back.size() - 1 - i] - steps[i]) < 1e-9);
                    // along the stripes nothing changes
                    std::vector<double> none;
                    surface.append_upper_steps(1., 0., 1., 50., none);
                    REQUIRE(none.empty());
                }
    REQUIRE(lower_strips > 100);
    REQUIRE(upper_strips > 100);
    // without that share it is the surface it was before
    const MixedGradient::GradientCourse course = make_course(2, 20.);
    const MixedGradient::PassLimits     limits(0.2, 0.04, 0.16);
    MixedGradient::GradientCourse       lying = course;
    lying.dir = {1., 0., 0.};
    const MixedGradient::PassSurface old(lying, 0.1, 0., 0.2, limits);
    for (double x = -5.; x < 25.; x += 0.1)
        REQUIRE(old.upper_floor(x, 0.) == old.bottom_height(x, 0.));
}

TEST_CASE("Top and bottom faces: as many lines have a filament as its share is", "[MixedGradient]")
{
    for (int colours = 2; colours <= 4; ++colours)
        for (const bool circular : {false, true}) {
            const MixedGradient::GradientCourse course = make_course(colours, 20., circular, circular);
            const double lo = circular ? -1.3 : 0., hi = double(course.segments()) + (circular ? 2.7 : 0.);
            // 100 lines next to each other, there and back
            std::vector<std::vector<MixedGradient::LinePiece>> lines;
            for (long line = -50; line < 50; ++line) {
                const bool back = line % 2 != 0;
                lines.emplace_back(MixedGradient::cut_line(course, back ? hi : lo, back ? lo : hi, 600., MixedGradient::line_threshold(line), 1.));
                double before = 0.;
                for (const MixedGradient::LinePiece &piece : lines.back()) {
                    REQUIRE(piece.filament >= 1);
                    REQUIRE((piece.end - before) * 600. >= 1. - 1e-6);
                    before = piece.end;
                }
                REQUIRE(before == 1.);
            }
            for (double t = 0.005; t < 1.; t += 0.01) {
                const double          s    = lo + t * (hi - lo);
                const long            k    = course.segment_at(s);
                std::map<unsigned int, double> found;
                for (size_t i = 0; i < lines.size(); ++i) {
                    const double at = i % 2 != 0 ? 1. - t : t; // line -50 runs forwards
                    for (const MixedGradient::LinePiece &piece : lines[i])
                        if (at <= piece.end) {
                            found[piece.filament] += 0.01;
                            break;
                        }
                }
                REQUIRE(std::abs(found[course.to(k)] - course.share_to(s, k)) < 0.07);
                REQUIRE(std::abs(found[course.to(k)] + found[course.from(k)] - 1.) < 0.07);
            }
        }
    // across the gradient a line has one filament
    const MixedGradient::GradientCourse course = make_course(2, 20., false, false);
    int second = 0;
    for (long line = 0; line < 1000; ++line) {
        const auto pieces = MixedGradient::cut_line(course, 0.3, 0.3, 30., MixedGradient::line_threshold(line), 1.);
        REQUIRE(pieces.size() == 1);
        second += pieces.front().filament == course.to(0) ? 1 : 0;
    }
    REQUIRE(std::abs(second - 300) <= 3);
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

TEST_CASE("Strength: a more see-through filament gets a larger share", "[MixedGradient]")
{
    // yellow (TD 9.5) against cyan (5.5): what looks half and half needs 63 % yellow
    const auto strengths = MixedGradient::strengths_of({9.5, 5.5});
    REQUIRE(std::abs(MixedGradient::printed_share(0.5, strengths[1], strengths[0]) - 9.5 / 15.) < 1e-9);
    // there and back
    for (double share = 0.; share <= 1.; share += 0.05)
        REQUIRE(std::abs(MixedGradient::seen_share(MixedGradient::printed_share(share, 1., 1.7), 1., 1.7) - share) < 1e-9);
    // one unknown value: all count the same, and nothing changes
    for (const double strength : MixedGradient::strengths_of({9.5, 0.}))
        REQUIRE(strength == 1.);
    REQUIRE(MixedGradient::printed_share(0.3, 1., 1.) == 0.3);
    // never more than 1 to 4
    REQUIRE(MixedGradient::strengths_of({0.1, 40.})[0] == MixedGradient::MAX_STRENGTH_RATIO);
}

TEST_CASE("Strength: strips, tilted passes and lines agree with the shares", "[MixedGradient]")
{
    for (const bool circular : {false, true}) {
        MixedGradient::GradientCourse course = make_course(3, 30., circular);
        course.dir       = {1., 0., 0.};
        course.strengths = MixedGradient::strengths_of({9.5, 5.5, 2.});
        const MixedGradient::PassLimits limits(0.2, 0.04, 0.16);
        const MixedGradient::PassSurface surface(course, 0.1, 0., 0.2, limits);
        double before = surface.bottom_height(0., 0.);
        for (int i = 1; i < 3000; ++i) {
            const double x = i * 0.01, s = course.s_at(x, 0., 0.1);
            const long   k = course.segment_at(s);
            const double share = course.share_to(s, k), lower = k % 2 == 0 ? share : 1. - share;
            REQUIRE(std::abs(surface.bottom_height(x, 0.) - std::clamp(lower * 0.2, 0.04, 0.16)) < 1e-9);
            // no jumps, and never steeper than it says
            REQUIRE(std::abs(surface.bottom_height(x, 0.) - before) <= surface.steepness() * 0.01 + 1e-9);
            before = surface.bottom_height(x, 0.);
        }
        for (const double threshold : {0.1, 0.5, 0.9})
            for (const MixedGradient::PassLimits &how : {limits, MixedGradient::PassLimits()})
                for (const MixedGradient::Strip &strip : MixedGradient::cut_layer(course, 0., double(course.segments()), 0.2, how, threshold))
                    for (const double part : {0.01, 0.5, 0.99}) {
                        const MixedGradient::Cut alone = MixedGradient::cut_at(course, strip.from + part * (strip.to - strip.from), 0.2, how, threshold);
                        REQUIRE(alone.whole == strip.cut.whole);
                        REQUIRE(alone.upper == strip.cut.upper);
                    }
    }
}

// "Fewer tool changes in gradients": the filament with the lower number is always the lower one of a segment.
TEST_CASE("With a fixed rank the filament with the highest number is never in a lower pass", "[Gradient]")
{
    using namespace MixedGradient;
    const unsigned int numbers[6][3] = {{1, 2, 3}, {1, 3, 2}, {2, 1, 3}, {2, 3, 1}, {3, 1, 2}, {3, 2, 1}};
    const PassLimits   limits(.2, .04, .16);

    long points = 0, wrong = 0, steps = 0, not_reported = 0, too_many = 0;
    for (int colours = 2; colours <= 4; ++colours)
        for (int kind = 0; kind < 3; ++kind)
            for (int order = 0; order < 6; ++order)
                for (double angle : {.1, .7, 1.5})
                    for (double length : {6., 30.}) {
                        GradientCourse course;
                        for (int i = 0; i < colours; ++i)
                            course.stops.push_back(colours == 4 ? (unsigned int) ((i * 3 + order) % 4 + 1) : numbers[order][i]);
                        course.dir       = {std::sin(angle), 0., std::cos(angle)};
                        course.length_mm = length;
                        course.circular  = kind > 0;
                        course.repeating = kind > 1;
                        if (order % 2 == 1)
                            course.strengths = {1., 1.7, 2.5, 1.2};
                        course.ranked = true;
                        const unsigned int highest = *std::max_element(course.stops.begin(), course.stops.end());

                        for (int layer = 1; layer < 60; layer += 3) {
                            const double      z = layer * .2 + .1, threshold = layer_threshold(layer);
                            const PassSurface surface(course, z, z - .1, .2, limits, pure_share(.2, limits, threshold));
                            const double      from = surface.gx * -5. + surface.c, to = surface.gx * 25. + surface.c;
                            const std::vector<Strip> strips = cut_layer(course, from - .01, to + .01, .2, limits, threshold);
                            const bool any_split = std::any_of(strips.begin(), strips.end(), [](const Strip &strip) { return !strip.cut.whole; });
                            if (!any_split)
                                continue;
                            for (const Strip &strip : strips) {
                                // see add_tilted() in PrintObjectSlice.cpp
                                const bool two_passes = !strip.cut.whole || pure_strip_is_lower(course, strip);
                                if (two_passes && (strip.cut.whole ? strip.cut.upper : strip.cut.lower) == highest)
                                    ++too_many;
                                for (int i = 1; i < 10; ++i) {
                                    const double s = strip.from + (strip.to - strip.from) * i / 10., x = (s - surface.c) / surface.gx;
                                    const double lower = surface.bottom_height(x, 0.), floor = surface.upper_floor(x, 0.);
                                    ++points;
                                    // The upper pass starts where the lower one ends, or on the last layer where it prints alone.
                                    if (two_passes ? std::abs(floor - lower) > 1e-9 : floor != 0.)
                                        ++wrong;
                                    if (!strip.cut.whole) {
                                        const long   k     = course.segment_at(s);
                                        const double share = strip.cut.lower == course.to(k) ? course.share_to(s, k) : 1. - course.share_to(s, k);
                                        if (std::abs(lower / .2 - std::clamp(share, .2, .8)) > 1e-9)
                                            ++wrong;
                                    }
                                }
                            }
                            std::vector<double> reported;
                            surface.append_upper_steps(-5., 0., 25., 0., reported);
                            const int samples = 1500;
                            bool      before  = surface.upper_floor(-5., 0.) == 0.;
                            for (int i = 1; i <= samples; ++i) {
                                const double t   = double(i) / samples;
                                const bool   now = surface.upper_floor(-5. + 30. * t, 0.) == 0.;
                                if (now != before) {
                                    ++steps;
                                    if (std::none_of(reported.begin(), reported.end(), [&](double r) { return std::abs(r - t) < 2. / samples; }))
                                        ++not_reported;
                                }
                                before = now;
                            }
                        }
                    }
    CHECK(points > 100000);
    CHECK(wrong == 0);
    CHECK(steps > 1000);
    CHECK(not_reported == 0);
    CHECK(too_many == 0);
}
