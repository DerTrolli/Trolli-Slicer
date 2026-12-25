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
