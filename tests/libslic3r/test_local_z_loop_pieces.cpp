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

namespace {

double plastic(const std::vector<LocalZLoopPieces::Run> &runs)
{
    double sum = 0.;
    for (const LocalZLoopPieces::Run &run : runs)
        for (const ExtrusionPath &path : run.paths)
            sum += path.total_volume();
    return sum;
}

LocalZLoopPieces::Run piece(ExtrusionPath path, int wall)
{
    path.inset_idx = wall;
    return {ExtrusionPaths{std::move(path)}, wall};
}

} // namespace

TEST_CASE("Loop pieces: the outer wall begins and ends on the inner one", "[LocalZLoopPieces]")
{
    for (const double length : {0.5, 1., 2., 3., 6., 9., 40.})
        for (int directions = 0; directions < 4; ++directions) {
            // borders at x = 0 and x = length
            std::vector<LocalZLoopPieces::Run> runs = {piece(wall({{0, 0.43}, {length, 0.43}}, 0.45f, erPerimeter), 1), piece(wall({{0, 0}, {length, 0}}), 0)};
            if (directions & 1)
                LocalZLoopPieces::reverse_run(runs[0].paths);
            if (directions & 2)
                LocalZLoopPieces::reverse_run(runs[1].paths);
            const double before = plastic(runs);
            LocalZLoopPieces::end_inside(runs);
            const LocalZLoopPieces::Run &outer = runs.back();
            REQUIRE(outer.wall == 0);
            const bool one_end = length < 2.6; // too short for both
            REQUIRE(outer.ends_inside);
            require_continuous(outer.paths);
            REQUIRE(outer.paths.front().role() == erPerimeter);
            REQUIRE(outer.paths.back().role() == (one_end ? erExternalPerimeter : erPerimeter));
            REQUIRE(runs.size() == (length < 9.5 ? 1 : 2)); // a short inner wall is taken along
            REQUIRE(std::abs(plastic(runs) / before - 1.) < (one_end ? 0.04 : 0.02));
            for (const LocalZLoopPieces::Run &run : runs)
                for (const ExtrusionPath &path : run.paths)
                    for (const Point &p : path.polyline.points) {
                        REQUIRE(unscale<double>(p.x()) > -1e-3);
                        REQUIRE(unscale<double>(p.x()) < length + 1e-3);
                        REQUIRE(unscale<double>(p.y()) > -1e-3);
                        REQUIRE(unscale<double>(p.y()) < 0.431);
                    }
            // the visible line still reaches the borders
            double x0 = 1e9, x1 = -1e9;
            for (const ExtrusionPath &path : outer.paths)
                for (const Point &p : path.polyline.points)
                    if (p.y() == 0) {
                        x0 = std::min(x0, unscale<double>(p.x()));
                        x1 = std::max(x1, unscale<double>(p.x()));
                    }
            REQUIRE(x0 < 0.09);
            REQUIRE(x1 > length - 0.09);
        }
}

TEST_CASE("Loop pieces: without an inner wall beside it the outer one stays as it is", "[LocalZLoopPieces]")
{
    const ExtrusionPath outer = wall({{0, 0}, {20, 0}});
    // too far away; leading the other way; the third wall; not there
    for (const LocalZLoopPieces::Run &other : {piece(wall({{0, 1}, {20, 1}}), 1), piece(wall({{-20, 0.43}, {0, 0.43}}), 1), piece(wall({{0, 0.43}, {20, 0.43}}), 2),
                                               piece(ExtrusionPath(erPerimeter), 1)}) {
        std::vector<LocalZLoopPieces::Run> runs = {other, piece(outer, 0)};
        LocalZLoopPieces::end_inside(runs);
        REQUIRE(runs.back().paths.size() == 1);
        REQUIRE(runs.back().paths.front().polyline.points == outer.polyline.points);
        REQUIRE_FALSE(runs.back().ends_inside);
    }
}

TEST_CASE("Loop pieces: around corners, with several lines, one inner wall between two outer ones", "[LocalZLoopPieces]")
{
    // inner wall with a corner and an overhang in it, its two ends serve different outer walls
    ExtrusionPath first = wall({{0, 0.43}, {1, 0.43}, {1.5, 0.43}}, 0.45f, erPerimeter), second = wall({{1.5, 0.43}, {5, 0.43}, {5, 8}}, 0.45f, erOverhangPerimeter);
    first.inset_idx = second.inset_idx = 1;
    std::vector<LocalZLoopPieces::Run> runs = {{{first, second}, 1}, piece(wall({{0, 0}, {4, 0}}), 0), piece(wall({{4.57, 8}, {4.57, 4}}), 0)};
    const double before = plastic(runs);
    LocalZLoopPieces::end_inside(runs);
    REQUIRE(runs.size() == 3);
    for (const LocalZLoopPieces::Run &run : runs)
        require_continuous(run.paths);
    REQUIRE(runs[1].ends_inside);
    REQUIRE(runs[2].ends_inside);
    REQUIRE(std::abs(plastic(runs) / before - 1.) < 0.02);
}

TEST_CASE("Loop pieces: slanted borders cost no plastic", "[LocalZLoopPieces]")
{
    for (const double ahead : {-1., -0.8, -0.4, -0.1, 0., 0.1, 0.3, 0.6, 1.}) {
        std::vector<LocalZLoopPieces::Run> runs = {piece(wall({{ahead, 0.43}, {20 + ahead, 0.43}}, 0.45f, erPerimeter), 1), piece(wall({{0, 0}, {20, 0}}), 0)};
        const double before = plastic(runs);
        LocalZLoopPieces::end_inside(runs);
        REQUIRE(runs.back().ends_inside);
        require_continuous(runs.back().paths);
        REQUIRE(runs.back().paths.front().role() == erPerimeter);
        REQUIRE(runs.back().paths.back().role() == erPerimeter);
        REQUIRE(std::abs(plastic(runs) - before) < 0.08 * 0.12); // 0.12 mm of the line
        for (const ExtrusionPath &path : runs.back().paths)
            for (const Point &p : path.polyline.points) // inside the slanted borders
                REQUIRE(unscale<double>(p.x()) > ahead * unscale<double>(p.y()) / 0.43 - 1e-3);
    }
}

TEST_CASE("Loop pieces: the next stripe of the same colour is another wall", "[LocalZLoopPieces]")
{
    std::vector<LocalZLoopPieces::Run> runs = {piece(wall({{1, 0.43}, {1.5, 0.43}}, 0.45f, erPerimeter), 1), piece(wall({{-1, 0.43}, {-0.5, 0.43}}, 0.45f, erPerimeter), 1),
                                               piece(wall({{0, 0}, {0.5, 0}}), 0)};
    LocalZLoopPieces::end_inside(runs);
    REQUIRE(runs.size() == 3);
    REQUIRE_FALSE(runs.back().ends_inside);
}

TEST_CASE("Loop pieces: the rest of the inner wall leads to the outer one", "[LocalZLoopPieces]")
{
    const auto pair = [](double x, double length, size_t position = 0) {
        std::vector<LocalZLoopPieces::Run> runs = {piece(wall({{x, 0.43}, {x + length, 0.43}}, 0.45f, erPerimeter), 1), piece(wall({{x, 0}, {x + length, 0}}), 0)};
        for (LocalZLoopPieces::Run &run : runs)
            run.position = position;
        return runs;
    };

    SECTION("in every direction")
    {
        for (int directions = 0; directions < 4; ++directions) {
            auto runs = pair(0, 20);
            if (directions & 1)
                LocalZLoopPieces::reverse_run(runs[0].paths);
            if (directions & 2)
                LocalZLoopPieces::reverse_run(runs[1].paths);
            LocalZLoopPieces::end_inside(runs);
            const double before    = plastic(runs);
            const Point  outer_end = runs[1].paths.back().last_point();
            REQUIRE(LocalZLoopPieces::join_inner_rests(runs) == 1);
            REQUIRE(runs.size() == 2);
            REQUIRE(runs[0].wall == 1);
            REQUIRE(runs[0].paths.back().last_point() == runs[1].paths.front().first_point());
            REQUIRE(runs[1].paths.back().last_point() == outer_end);
            REQUIRE(std::abs(plastic(runs) - before) < 1e-3 * before);
            require_continuous(runs[0].paths);
            require_continuous(runs[1].paths);
        }
    }

    SECTION("pairs far apart are printed one after the other")
    {
        auto a = pair(0, 20), b = pair(50, 20);
        std::vector<LocalZLoopPieces::Run> runs = {a[0], b[0], a[1], b[1]};
        LocalZLoopPieces::end_inside(runs);
        REQUIRE(LocalZLoopPieces::join_inner_rests(runs) == 2);
        REQUIRE(runs.size() == 4);
        for (size_t i = 0; i < 4; i += 2) {
            REQUIRE(runs[i].wall == 1);
            REQUIRE(runs[i + 1].wall == 0);
            REQUIRE(runs[i].paths.back().last_point() == runs[i + 1].paths.front().first_point());
        }
    }

    SECTION("not across a whole loop, and never the outer wall first")
    {
        auto runs = pair(0, 20);
        runs[1].position = 1;
        LocalZLoopPieces::end_inside(runs);
        REQUIRE(LocalZLoopPieces::join_inner_rests(runs) == 0);
        REQUIRE(runs[0].position == 0);
        REQUIRE(runs[1].position == 1);

        auto other = pair(0, 20);
        std::swap(other[0], other[1]);
        LocalZLoopPieces::end_inside(other);
        REQUIRE(LocalZLoopPieces::join_inner_rests(other) == 0);
        REQUIRE(other[0].wall == 0);
    }

    SECTION("an outer wall in between needs its inner wall first")
    {
        // the inner wall serves two outer ones, the second one begins where its rest ends
        std::vector<LocalZLoopPieces::Run> runs = {piece(wall({{0, 0.43}, {40, 0.43}}, 0.45f, erPerimeter), 1), piece(wall({{0, 0.86}, {40, 0.86}}), 0),
                                                   piece(wall({{0, 0}, {40, 0}}), 0)};
        LocalZLoopPieces::end_inside(runs);
        REQUIRE(LocalZLoopPieces::join_inner_rests(runs) <= 1);
        REQUIRE(runs.size() == 3);
        REQUIRE(runs[0].wall == 1);
    }
}
