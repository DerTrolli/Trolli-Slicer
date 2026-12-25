// Trolli Slicer: walls over open air have to be found, or a gradient changes their filament in the middle of the air.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/GCode/LocalZLoopPieces.hpp"
#include "libslic3r/WallBridges.hpp"

using namespace Slic3r;

namespace {

const WallBridges::Walls WALLS{0.42, 0.41, 2};

ExPolygon box(double x0, double y0, double x1, double y1)
{
    return ExPolygon(Polygon(Points{Point::new_scale(x0, y0), Point::new_scale(x1, y0), Point::new_scale(x1, y1), Point::new_scale(x0, y1)}));
}

ExPolygon with_hole(ExPolygon outside, const ExPolygon &hole)
{
    outside.holes.emplace_back(hole.contour);
    outside.holes.back().reverse();
    return outside;
}

Polygon circle(double r, int corners)
{
    Polygon out;
    for (int i = 0; i < corners; ++i)
        out.points.emplace_back(Point::new_scale(r * std::cos(2. * M_PI * i / corners), r * std::sin(2. * M_PI * i / corners)));
    return out;
}

bool covers(const ExPolygons &area, double x, double y)
{
    const Point point = Point::new_scale(x, y);
    return std::any_of(area.begin(), area.end(), [&point](const ExPolygon &e) { return e.contains(point); });
}

} // namespace

TEST_CASE("Wall bridges: a beam between two posts", "[WallBridges]")
{
    const ExPolygons below{box(0, 0, 8, 2), box(18, 0, 26, 2)};
    const ExPolygons beam{box(0, 0, 26, 2)};
    const ExPolygons found = WallBridges::find(beam, below, WALLS);
    // all four walls and what is between them are one area
    REQUIRE(found.size() == 1);
    REQUIRE(found.front().holes.empty());
    for (double y : {0.21, 0.62, 1., 1.38, 1.79})
        for (double x : {5.5, 8., 13., 18., 20.5})
            REQUIRE(covers(found, x, y));
    // with a grip of 3 mm, not more
    REQUIRE_FALSE(covers(found, 4.5, 0.21));
    REQUIRE_FALSE(covers(found, 21.5, 0.21));
    // nothing over solid ground, nothing without ground
    REQUIRE(WallBridges::find(beam, beam, WALLS).empty());
    REQUIRE(WallBridges::find(beam, {}, WALLS).empty());
}

TEST_CASE("Wall bridges: a loop that starts over the air", "[WallBridges]")
{
    const ExPolygons below{box(0, 0, 8, 2), box(18, 0, 26, 2)};
    double           size = 0.;
    // the same beam, its outline starts at different places
    for (double start : {13., 9., 17.9, 4.}) {
        const ExPolygons beam{ExPolygon(Polygon(Points{Point::new_scale(start, 0.), Point::new_scale(26, 0), Point::new_scale(26, 2),
                                                       Point::new_scale(0, 2), Point::new_scale(0, 0)}))};
        const ExPolygons found = WallBridges::find(beam, below, WALLS);
        REQUIRE(found.size() == 1);
        REQUIRE(covers(found, 13., 0.21));
        REQUIRE(covers(found, 13., 1.79));
        if (size == 0.)
            size = area(found);
        REQUIRE(std::abs(area(found) - size) < 0.01 * size);
    }
    // the pieces themselves
    const Polygon             line(Points{Point::new_scale(13, 0), Point::new_scale(26, 0), Point::new_scale(26, 2), Point::new_scale(0, 2), Point::new_scale(0, 0)});
    const WallBridges::Loop   loop(line);
    const std::vector<WallBridges::Span> air = WallBridges::air_of(loop, to_polygons(ExPolygons{box(-1, -1, 8, 3), box(18, -1, 27, 3)}));
    REQUIRE(air.size() == 2);
    for (const WallBridges::Span &span : air) {
        REQUIRE(std::abs(span.to - span.from - scale_(10.)) < scale_(0.01));
        REQUIRE(WallBridges::is_bridge(loop, span));
    }
}

TEST_CASE("Wall bridges: what is held at one end only or not at all is none", "[WallBridges]")
{
    // a finger, a wide shelf along a wall
    REQUIRE(WallBridges::find({box(0, 0, 20, 2)}, {box(0, 0, 8, 2)}, WALLS).empty());
    REQUIRE(WallBridges::find({box(0, 0, 50, 12)}, {box(0, 0, 50, 10)}, WALLS).empty());
    // the first layer of a cap on a stem: whole loops in the air, also around a hole in it
    REQUIRE(WallBridges::find({box(0, 0, 30, 30)}, {box(10, 10, 20, 20)}, WALLS).empty());
    REQUIRE(WallBridges::find({with_hole(box(0, 0, 30, 30), box(3, 3, 6, 6))}, {box(10, 10, 20, 20)}, WALLS).empty());
    // a short gap, and a steep overhang between two corners: the wall beside it holds the line
    REQUIRE(WallBridges::find({box(0, 0, 20, 2)}, {box(0, 0, 9.5, 2), box(10.5, 0, 20, 2)}, WALLS).empty());
    REQUIRE(WallBridges::find({box(0, 0, 20, 20)}, {box(0, 0.55, 20, 20)}, WALLS).empty());
}

TEST_CASE("Wall bridges: hole and niche", "[WallBridges]")
{
    // A room with walls of 2 mm and a window of 10 mm in one of them: the beam over it has the outline and the hole of the room.
    const ExPolygon  room = with_hole(box(0, 0, 30, 30), box(2, 2, 28, 28));
    const ExPolygons below = diff_ex(ExPolygons{room}, ExPolygons{box(10, -1, 20, 3)});
    const ExPolygons found = WallBridges::find({room}, below, WALLS);
    REQUIRE(found.size() == 1);
    REQUIRE(covers(found, 15., 0.21));
    REQUIRE(covers(found, 15., 1.79));
    REQUIRE_FALSE(covers(found, 15., 29.));

    // two windows with a post of 4 mm between them are one bridge, with 12 mm they are two
    for (double post : {4., 12.}) {
        const ExPolygons two = diff_ex(ExPolygons{box(0, 0, 60, 2)}, ExPolygons{box(10, -1, 18, 3), box(18 + post, -1, 26 + post, 3)});
        REQUIRE(WallBridges::find({box(0, 0, 60, 2)}, two, WALLS).size() == (post < 5. ? 1 : 2));
    }
}

TEST_CASE("Wall bridges: the notch at the top of an arch", "[WallBridges]")
{
    // the wall outside goes straight over the gap, the one inside runs around a notch
    const ExPolygon  notched(Polygon(Points{Point::new_scale(0, 0), Point::new_scale(12, 0), Point::new_scale(13, 2), Point::new_scale(14, 0),
                                            Point::new_scale(26, 0), Point::new_scale(26, 3), Point::new_scale(0, 3)}));
    const ExPolygons found = WallBridges::find({notched}, {box(0, 0, 11.5, 3), box(14.5, 0, 26, 3)}, WALLS);
    REQUIRE(found.size() == 1);
    REQUIRE(covers(found, 13., 2.79));
    REQUIRE(covers(found, 12.2, 1.));
    REQUIRE(covers(found, 9.5, 0.21));
    // without that wall it is no bridge
    const ExPolygon  arch(Polygon(Points{Point::new_scale(0, 0), Point::new_scale(12, 0), Point::new_scale(12, 5), Point::new_scale(14, 5),
                                         Point::new_scale(14, 0), Point::new_scale(26, 0), Point::new_scale(26, 9), Point::new_scale(0, 9)}));
    REQUIRE_FALSE(covers(WallBridges::find({arch}, {box(0, 0, 11, 9), box(15, 0, 26, 9)}, WALLS), 11.8, 0.21));
}

TEST_CASE("Wall bridges: thin walls", "[WallBridges]")
{
    for (double y : {0.35, 0.6, 1.1}) {
        const ExPolygons found = WallBridges::find({box(0, 0, 26, y)}, {box(0, 0, 8, y), box(18, 0, 26, y)}, WALLS);
        REQUIRE(found.size() == 1);
        REQUIRE(covers(found, 13., 0.5 * y));
        REQUIRE(covers(found, 6., 0.5 * y));
    }
}

TEST_CASE("Wall bridges: a steep overhang is none", "[WallBridges]")
{
    // A ledge along a flank: the inner wall still rests on the layer below, or it hangs beside it like the outer one.
    for (double ledge : {0.65, 0.7, 0.8, 1., 1.05, 1.1, 1.5}) {
        REQUIRE(WallBridges::find({box(0, 0, 40, 20)}, {box(0, ledge, 40, 20)}, WALLS).empty());
        REQUIRE(WallBridges::find({box(0, 0, 40, 20)}, {box(0, ledge, 40, 20 - ledge)}, WALLS).empty());
    }
    // the same between two walls: the line hangs from one to the other, but only if the wall beside it is in the air as well
    const ExPolygon niche(Polygon(Points{Point::new_scale(0, 0), Point::new_scale(8, 0), Point::new_scale(8, 5), Point::new_scale(28, 5),
                                         Point::new_scale(28, 0), Point::new_scale(36, 0), Point::new_scale(36, 12), Point::new_scale(0, 12)}));
    for (const auto &[ledge, bridge] : {std::make_pair(0.7, false), std::make_pair(1.5, true)}) {
        const ExPolygons filled = union_ex(ExPolygons{niche, box(7, 5. - ledge, 29, 6)});
        REQUIRE(covers(WallBridges::find(filled, {niche}, WALLS), 18., 5. - ledge + 0.21) == bridge);
    }
    // a ledge along a round wall inside, on half of it
    Points around, back;
    for (int i = 0; i <= 90; ++i) {
        const double a = M_PI * i / 90.;
        around.emplace_back(Point::new_scale(15. * std::cos(a), 15. * std::sin(a)));
        back.emplace_back(Point::new_scale(14. * std::cos(M_PI - a), 14. * std::sin(M_PI - a)));
    }
    const ExPolygon block = with_hole(box(-25, -25, 25, 25), ExPolygon(circle(15., 180)));
    Points ledge = around;
    append(ledge, back);
    const ExPolygons with_ledge = union_ex(ExPolygons{block}, offset_ex(ExPolygon(Polygon(ledge)), float(scale_(0.01))));
    REQUIRE(WallBridges::find(with_ledge, {block}, WALLS).empty());
}

TEST_CASE("Wall bridges: curved ones", "[WallBridges]")
{
    // a disc on two posts: the inner wall lands on them, the outer one hangs beside it all around
    const ExPolygons disc{ExPolygon(circle(12., 72))};
    ExPolygons       found = WallBridges::find(disc, {box(-11, -3, -7, 3), box(7, -3, 11, 3)}, WALLS);
    for (int i = 0; i < 36; ++i)
        for (double r : {11.38, 11.79}) {
            const double a = 2. * M_PI * i / 36.;
            if (std::abs(std::sin(a)) > 0.3 || r > 11.5)
                REQUIRE(covers(found, r * std::cos(a), r * std::sin(a)));
        }
    // on three legs that the outer wall touches here and there: no end over the air
    ExPolygons legs;
    for (double a : {M_PI / 2., M_PI * 7. / 6., M_PI * 11. / 6.})
        legs.emplace_back(box(9. * std::cos(a) - 2., 9. * std::sin(a) - 2., 9. * std::cos(a) + 2., 9. * std::sin(a) + 2.));
    found = WallBridges::find(disc, legs, WALLS);
    for (int i = 0; i < 72; ++i)
        REQUIRE(covers(found, 11.79 * std::cos(2. * M_PI * (i + 0.5) / 72.), 11.79 * std::sin(2. * M_PI * (i + 0.5) / 72.)));
    // on one post at its edge it is a cantilever
    REQUIRE(WallBridges::find(disc, {box(7, -5, 13, 5)}, WALLS).empty());
}

TEST_CASE("Wall bridges: short ground beside a bridge", "[WallBridges]")
{
    using WallBridges::Air;
    // a bridge at 20 to 30 mm of a loop of 100 mm, then ground, then a line in the air that is none
    const auto grips = [](double ground) {
        return WallBridges::with_grip({{{scale_(20.), scale_(30.)}, Air::Bridge}, {{scale_(30. + ground), scale_(60.)}, Air::Open}}, scale_(100.));
    };
    for (const auto &[ground, grip] : {std::make_pair(10., 3.), std::make_pair(4.5, 3.), std::make_pair(4., 2.5), std::make_pair(3., 1.5)}) {
        const std::vector<WallBridges::Span> out = grips(ground);
        REQUIRE(out.size() == 1);
        REQUIRE(std::abs(out.front().from - scale_(17.)) < 10.);
        REQUIRE(std::abs(out.front().to - scale_(30. + grip)) < 10.);
    }
    // a beam goes on as a finger that hangs freely: with a post of 2 mm it belongs to the bridge, with 8 mm it does not
    for (double post : {2., 8.}) {
        const ExPolygons found = WallBridges::find({box(0, 0, 40, 2)}, {box(0, 0, 8, 2), box(18, 0, 18 + post, 2)}, WALLS);
        REQUIRE(covers(found, 13., 0.21));
        REQUIRE(covers(found, 35., 0.21) == (post < 3.));
    }
}

TEST_CASE("Wall bridges: more walls over an underside", "[WallBridges]")
{
    // a table on four legs: one area inside of the walls, down to the legs
    const ExPolygons table{box(0, 0, 30, 30)}, legs{box(0, 0, 4, 4), box(26, 0, 30, 4), box(0, 26, 4, 30), box(26, 26, 30, 30)};
    const ExPolygons found = WallBridges::find_extra(table, legs, WALLS, 0.2);
    REQUIRE(found.size() == 1);
    for (double x : {1.5, 5., 15., 25., 28.5})
        REQUIRE(covers(found, x, 15.));
    REQUIRE(covers(found, 3., 3.));
    REQUIRE_FALSE(covers(found, 0.6, 15.));
    // not over solid ground, and not where the walls alone reach over the air
    REQUIRE(WallBridges::find_extra(table, table, WALLS, 0.2).empty());
    REQUIRE(WallBridges::find_extra(table, {box(0.8, 0.8, 29.2, 29.2)}, WALLS, 0.2).empty());
}

TEST_CASE("Wall bridges: the ends stay on solid ground", "[WallBridges]")
{
    // an outer and an inner wall from x = 5 to 21, open air from 8 to 18
    const auto wall = [](double y, ExtrusionRole role) {
        ExtrusionPaths run;
        for (const auto &[x0, x1, r] : {std::make_tuple(5., 8., role), std::make_tuple(8., 18., erOverhangPerimeter), std::make_tuple(18., 21., role)}) {
            ExtrusionPath path(r, 0.08, 0.42f, 0.2f);
            path.polyline.points = {Point::new_scale(x0, y), Point::new_scale(x1, y)};
            run.emplace_back(path);
        }
        return run;
    };
    std::vector<LocalZLoopPieces::Run> runs{{wall(0.62, erPerimeter), 1, 0}, {wall(0.21, erExternalPerimeter), 0, 0}};
    LocalZLoopPieces::end_inside(runs, WallBridges::GRIP, WallBridges::MIN_GRIP);
    REQUIRE(runs.size() == 2);
    REQUIRE(runs[1].ends_inside);
    for (const LocalZLoopPieces::Run &run : runs)
        for (const Point &end : {run.paths.front().first_point(), run.paths.back().last_point()}) {
            const double x = unscale<double>(end.x());
            REQUIRE((x < 8. - WallBridges::MIN_GRIP + 0.01 || x > 18. + WallBridges::MIN_GRIP - 0.01));
        }
}
