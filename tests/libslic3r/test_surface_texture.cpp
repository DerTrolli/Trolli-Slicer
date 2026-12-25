// Trolli Slicer: a relief pressed into the surface of a part (SurfaceTexture), and the paint on it.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/Geometry.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/PaintTransfer.hpp"
#include "libslic3r/SurfaceTexture.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleSelector.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>

using namespace Slic3r;

namespace {

constexpr size_t COLORS = 2;

// a cube of 20 mm whose sides have the filament `state` up to a height of 8 mm, and a seam line
ModelVolume *painted_cube(Model &model, int state)
{
    ModelObject *object = model.add_object();
    object->add_instance();
    ModelVolume *volume = object->add_volume(make_cube(20., 20., 20.), false);
    auto         paint  = [volume](const Vec3d &direction, double end, int state) {
        TriangleSelector selector(volume->mesh());
        const auto       marker = EnforcerBlockerType(200);
        for (int face = 0; face < int(volume->mesh().its.indices.size()); ++face)
            selector.set_facet(face, marker);
        selector.bake_ramp(
            marker, Transform3d::Identity(), 0.05f, [&](const Vec3f &p) { return direction.dot(p.cast<double>()); },
            [&](double position) { return (long long) (position < end ? 0 : 1); }, [&](long long bin) { return EnforcerBlockerType(bin == 0 ? state : 0); }, 50000000);
        return selector.serialize();
    };
    PaintSet set;
    set[1]      = paint(Vec3d::UnitX(), 5., 2);
    set[COLORS] = paint(Vec3d::UnitZ(), 8., state);
    apply_paint(*volume, std::move(set));
    return volume;
}

double area(const indexed_triangle_set &its)
{
    double sum = 0.;
    for (const auto &f : its.indices)
        sum += 0.5 * (its.vertices[f[1]] - its.vertices[f[0]]).cast<double>().cross((its.vertices[f[2]] - its.vertices[f[0]]).cast<double>()).norm();
    return sum;
}

double painted_area(const indexed_triangle_set &its, const TriangleSelector::TriangleSplittingData &data, int state)
{
    const TriangleMesh mesh(its);
    TriangleSelector   selector(mesh);
    selector.deserialize(data);
    CHECK(selector.serialize() == data);
    return area(selector.get_facets(EnforcerBlockerType(state)));
}

} // namespace

TEST_CASE("Surface texture: patterns repeat without a step", "[SurfaceTexture]")
{
    for (int i = 0; i < int(TexturePattern::Count); ++i) {
        const HeightMap map = make_texture_pattern(TexturePattern(i));
        REQUIRE_FALSE(map.empty());
        float lowest = 1.f, highest = 0.f, step = 0.f;
        for (int k = 0; k < 400; ++k) {
            const double t = k / 400.;
            for (int j = 0; j < 400; ++j) {
                lowest  = std::min(lowest, map.at(Vec2d(t, j / 400.)));
                highest = std::max(highest, map.at(Vec2d(t, j / 400.)));
            }
            step = std::max({step, std::abs(map.at(Vec2d(t, 0.0001)) - map.at(Vec2d(t, 0.9999))), std::abs(map.at(Vec2d(0.0001, t)) - map.at(Vec2d(0.9999, t)))});
        }
        CHECK(lowest < 0.15f);
        CHECK(highest > 0.85f);
        CHECK(step < 0.05f);
    }
}

TEST_CASE("Surface texture: relief on the sides of a cube", "[SurfaceTexture]")
{
    Model                model;
    const ModelVolume   *volume = painted_cube(model, 40);
    SurfaceTextureParams params;
    for (int pattern = 0; pattern < int(TexturePattern::Count); ++pattern) {
        const SurfaceTextureResult result = SurfaceTextureJob(*volume, Transform3d::Identity(), make_texture_pattern(TexturePattern(pattern)), params).run();
        REQUIRE(result.error == SurfaceTextureResult::Error::None);
        CHECK_FALSE(result.coarser);
        CHECK(its_num_open_edges(result.its) == 0);
        const TriangleMesh mesh(result.its);
        const Vec3d        size = mesh.bounding_box().size();
        std::printf("      pattern %d: %zu triangles, %.2f x %.2f x %.2f mm, volume %.1f mm3\n", pattern, result.its.indices.size(), size.x(), size.y(), size.z(), its_volume(result.its));
        CHECK(size.x() > 20.3);
        CHECK(size.x() < 20.81);
        CHECK(std::abs(size.z() - 20.) < 1e-4);
        CHECK(its_volume(result.its) > 8050.f);
        CHECK(its_volume(result.its) < 8000.f + 1600.f * 0.4f + 10.f);
        // The painted area only grows, by the slopes of the relief: 80 mm x 8 mm of the sides and the bottom.
        const double colored = painted_area(result.its, result.paint[COLORS], 40);
        CHECK(colored > 0.98 * (640. + 400.));
        CHECK(colored < 1.5 * (640. + 400.));
        CHECK(painted_area(result.its, result.paint[1], 2) > 0.98 * (2. * 5. * 20. + 20. * 20. + 2. * 5. * 20.));
        CHECK(result.paint[0].triangles_to_split.empty());
        // bottom and top are as they were
        for (const auto &v : result.its.vertices)
            if (v.z() < 1e-5f || v.z() > 20.f - 1e-5f) {
                CHECK(v.x() > -1e-4f);
                CHECK(v.x() < 20.f + 1e-4f);
            }
    }
}

TEST_CASE("Surface texture: only where a filament is painted", "[SurfaceTexture]")
{
    Model                model;
    const ModelVolume   *volume = painted_cube(model, 3);
    SurfaceTextureParams params;
    params.filament = 3;
    const SurfaceTextureResult result = SurfaceTextureJob(*volume, Transform3d::Identity(), make_texture_pattern(TexturePattern::Knurl), params).run();
    REQUIRE(result.error == SurfaceTextureResult::Error::None);
    CHECK(its_num_open_edges(result.its) == 0);
    double below = 0., above = 0.;
    for (const auto &v : result.its.vertices) {
        const double out = std::max({-v.x(), v.x() - 20.f, -v.y(), v.y() - 20.f, 0.f});
        (v.z() < 8.2f ? below : above) = std::max(v.z() < 8.2f ? below : above, out);
    }
    CHECK(below > 0.3);
    CHECK(above < 1e-4);

    params.filament = 5; // not painted anywhere
    CHECK(SurfaceTextureJob(*volume, Transform3d::Identity(), make_texture_pattern(TexturePattern::Knurl), params).run().error == SurfaceTextureResult::Error::NothingInArea);
}

TEST_CASE("Surface texture: sizes are those on the bed", "[SurfaceTexture]")
{
    // twice as large and mirrored: the relief still stands out by 0.4 mm
    Model        model;
    ModelVolume *volume = painted_cube(model, 3);
    const Transform3d world = Geometry::translation_transform(Vec3d(5., 6., 7.)) * Geometry::rotation_transform(Vec3d(0., 0., 0.4)) * Geometry::scale_transform(Vec3d(-2., 2., 2.));
    volume->set_transformation(world);
    SurfaceTextureParams params;
    params.fade = 0.;
    const SurfaceTextureResult result = SurfaceTextureJob(*volume, world, make_texture_pattern(TexturePattern::Ribs), params).run();
    REQUIRE(result.error == SurfaceTextureResult::Error::None);
    CHECK(its_num_open_edges(result.its) == 0);
    double furthest = 0.;
    for (const auto &v : result.its.vertices)
        furthest = std::max<double>(furthest, v.x() - 20.f);
    CHECK(furthest > 0.18);
    CHECK(furthest < 0.201);
    CHECK(its_volume(result.its) > 8000.f);
}

TEST_CASE("Surface texture: limits and faults", "[SurfaceTexture]")
{
    Model                model;
    ModelObject         *object = model.add_object();
    object->add_instance();
    ModelVolume         *ball = object->add_volume(TriangleMesh(its_make_sphere(20., PI / 60.)), false);
    SurfaceTextureParams params;
    params.keep_flat_ends = false;
    params.edge           = 0.2;
    const HeightMap map   = make_texture_pattern(TexturePattern::Noise);

    const auto                 start  = std::chrono::steady_clock::now();
    const SurfaceTextureResult result = SurfaceTextureJob(*ball, Transform3d::Identity(), map, params).run();
    std::printf("      ball: %zu triangles in %.2f s\n", result.its.indices.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    REQUIRE(result.error == SurfaceTextureResult::Error::None);
    CHECK_FALSE(result.coarser);
    CHECK(its_num_open_edges(result.its) == 0);
    // the bottom does not get lower
    CHECK(TriangleMesh(result.its).bounding_box().min.z() > ball->mesh().bounding_box().min.z() - 1e-4);

    params.max_triangles = 50000;
    const SurfaceTextureResult limited = SurfaceTextureJob(*ball, Transform3d::Identity(), map, params).run();
    CHECK(limited.coarser);
    CHECK(limited.its.indices.size() <= 50000);
    CHECK(its_num_open_edges(limited.its) == 0);

    CHECK(SurfaceTextureJob(*ball, Transform3d::Identity(), map, params).run([]() { return true; }).error == SurfaceTextureResult::Error::Cancelled);
    CHECK(SurfaceTextureJob(*ball, Transform3d::Identity(), HeightMap(), params).run().error == SurfaceTextureResult::Error::NothingInArea);

    indexed_triangle_set open = ball->mesh().its;
    open.indices.pop_back();
    ModelVolume *with_hole = object->add_volume(TriangleMesh(open), false);
    CHECK(SurfaceTextureJob(*with_hole, Transform3d::Identity(), map, params).run().error == SurfaceTextureResult::Error::OpenEdges);
}
