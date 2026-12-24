// Trolli Slicer: wall loops cut at the borders of painted colours must not have more ends than borders.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/GCode/LocalZLoopPieces.hpp"

using namespace Slic3r;

namespace {

ExtrusionPath wall(std::initializer_list<std::pair<double, double>> points, float width = 0.42f, ExtrusionRole role = erExternalPerimeter)
{
    ExtrusionPath path(role, 0.08, width, 0.2f);
    for (const auto &[x, y] : points)
        path.polyline.points.emplace_back(Point::new_scale(x, y));
    return path;
}

ExtrusionPaths clip(const ExtrusionPaths &loop, const ExPolygons &mask)
{
    ExtrusionPaths out;
    for (const ExtrusionPath &path : loop)
        for (const Polyline &line : intersection_pl(Polylines{path.polyline}, mask))
            if (line.is_valid())
                out.emplace_back(line, path);
    return out;
}

ExPolygon box(double x0, double y0, double x1, double y1)
{
    return ExPolygon(Polygon(Points{Point::new_scale(x0, y0), Point::new_scale(x1, y0), Point::new_scale(x1, y1), Point::new_scale(x0, y1)}));
}

void require_continuous(const ExtrusionPaths &run)
{
    for (size_t i = 1; i < run.size(); ++i)
        REQUIRE(run[i - 1].last_point() == run[i].first_point());
    for (const ExtrusionPath &path : run)
        for (size_t i = 1; i < path.polyline.points.size(); ++i)
            REQUIRE(path.polyline.points[i - 1] != path.polyline.points[i]);
}

} // namespace

TEST_CASE("Loop pieces: the point where a loop was opened is no end", "[LocalZLoopPieces]")
{
    // opened in the middle of the lower side, which is inside the mask
    const ExtrusionPaths loop = {wall({{10, 0}, {20, 0}, {20, 20}, {0, 20}, {0, 0}, {10, 0}})};
    const ExPolygons     mask = {box(-1, -1, 21, 8.03)};
    ExtrusionPaths       clipped = clip(loop, mask);
    REQUIRE(clipped.size() == 2);
    const double length = LocalZLoopPieces::length_of(clipped);
    REQUIRE_FALSE(LocalZLoopPieces::is_complete(loop.front().length(), clipped));

    auto runs = LocalZLoopPieces::join(std::move(clipped));
    REQUIRE(runs.size() == 1);
    REQUIRE(runs.front().size() == 1); // one line, not two in a row
    require_continuous(runs.front());
    REQUIRE(std::abs(LocalZLoopPieces::length_of(runs.front()) - length) < scale_(0.001));
    REQUIRE(std::abs(unscale<double>(length) - 36.06) < 0.001);
}

TEST_CASE("Loop pieces: one that is not cut is complete", "[LocalZLoopPieces]")
{
    const ExtrusionPaths loop = {wall({{10, 0}, {20, 0}, {20, 20}}), wall({{20, 20}, {0, 20}, {0, 0}, {10, 0}}, 0.5f)};
    const double         length = LocalZLoopPieces::length_of(loop);
    REQUIRE(LocalZLoopPieces::is_complete(length, clip(loop, {box(-1, -1, 21, 21)})));
    REQUIRE_FALSE(LocalZLoopPieces::is_complete(length, clip(loop, {box(-1, -1, 21, 19.9)})));
    REQUIRE_FALSE(LocalZLoopPieces::is_complete(length, clip(loop, {box(-1, -1, 5, 21), box(5.05, -1, 21, 21)})));
}

TEST_CASE("Loop pieces: different lines stay apart but print without a stop", "[LocalZLoopPieces]")
{
    // an overhang in the middle, everything in the mask but the upper side
    const ExtrusionPaths loop = {wall({{5, 0}, {15, 0}}, 0.42f, erOverhangPerimeter), wall({{15, 0}, {20, 0}, {20, 20}, {0, 20}, {0, 0}, {5, 0}})};
    auto runs = LocalZLoopPieces::join(clip(loop, {box(-1, -1, 21, 10)}));
    REQUIRE(runs.size() == 1);
    REQUIRE(runs.front().size() == 3);
    require_continuous(runs.front());
    REQUIRE(runs.front()[1].role() == erOverhangPerimeter);
}

TEST_CASE("Loop pieces: every order and direction gives the same", "[LocalZLoopPieces]")
{
    const std::vector<ExtrusionPath> parts = {wall({{0, 0}, {1, 0}, {2, 0}}), wall({{2, 0}, {3, 1}}), wall({{3, 1}, {4, 1}, {5, 5}}), wall({{9, 9}, {10, 9}})};
    std::vector<size_t>              order = {0, 1, 2, 3};
    do {
        for (int directions = 0; directions < 16; ++directions) {
            ExtrusionPaths pieces;
            for (const size_t i : order) {
                pieces.push_back(parts[i]);
                if (directions & (1 << i))
                    pieces.back().reverse();
            }
            auto runs = LocalZLoopPieces::join(std::move(pieces));
            REQUIRE(runs.size() == 2);
            LocalZLoopPieces::order(runs, Point::new_scale(-1., 0.));
            REQUIRE(runs[0].size() == 1);
            REQUIRE(runs[0].front().polyline.points.size() == 6);
            REQUIRE(runs[0].front().first_point() == parts[0].first_point());
            REQUIRE(runs[0].front().last_point() == parts[2].last_point());
            REQUIRE(runs[1].front().first_point() == parts[3].first_point());
            require_continuous(runs[0]);
        }
    } while (std::next_permutation(order.begin(), order.end()));
}

TEST_CASE("Loop pieces: what may not be turned around is not", "[LocalZLoopPieces]")
{
    ExtrusionPath a = wall({{0, 0}, {2, 0}}), b = wall({{5, 0}, {2, 0}});
    a.set_reverse();
    b.set_reverse();
    REQUIRE(LocalZLoopPieces::join({a, b}).size() == 2);
    auto runs = LocalZLoopPieces::join({a});
    LocalZLoopPieces::order(runs, Point::new_scale(2., 0.));
    REQUIRE(runs.front().front().first_point() == a.first_point());
    REQUIRE(LocalZLoopPieces::join({}).empty());
}
