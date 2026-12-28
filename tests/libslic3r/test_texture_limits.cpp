// Trolli Slicer: what was added to OrcaSlicer's texture tool after BumpMesh: sharp edges, faces that stay flat, no new overhangs,
// and the edge fade in the default bake.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/Geometry.hpp"
#include "libslic3r/PNGReadWrite.hpp"
#include "libslic3r/TextureBake/TextureBakeDisplace.hpp"
#include "libslic3r/TextureBake/TextureBakeMesh.hpp"
#include "libslic3r/TextureDisplacement.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleSelector.hpp"

#include <boost/filesystem.hpp>

#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>

using namespace Slic3r;

namespace {

constexpr float DEPTH = 0.5f;

std::shared_ptr<std::vector<unsigned char>> white_png()
{
    const boost::filesystem::path path = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("trolli_limits_%%%%%%%%.png");
    REQUIRE(Slic3r::png::write_gray_to_file(path.string(), 8, 8, std::vector<uint8_t>(64, 255)));
    std::vector<unsigned char> bytes;
    {
        std::ifstream file(path.string(), std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
    boost::system::error_code ec;
    boost::filesystem::remove(path, ec);
    return std::make_shared<std::vector<unsigned char>>(std::move(bytes));
}

TextureDisplacementLayer white_layer() // lifts everything by DEPTH
{
    TextureDisplacementLayer layer;
    layer.slot         = 0;
    layer.image_data   = white_png();
    layer.depth_mm     = DEPTH;
    layer.tiling_scale = 10.f;
    return layer;
}

TextureDisplacementFacetsData paint(const indexed_triangle_set &its, const std::function<bool(const Vec3f &normal)> &which)
{
    const TriangleMesh mesh(its);
    TriangleSelector   selector(mesh);
    for (size_t i = 0; i < its.indices.size(); ++i) {
        const auto &t = its.indices[i];
        const Vec3f n = (its.vertices[t[1]] - its.vertices[t[0]]).cross(its.vertices[t[2]] - its.vertices[t[0]]).normalized();
        if (which(n))
            selector.set_facet(int(i), EnforcerBlockerType::ENFORCER);
    }
    TextureDisplacementFacetsData out;
    out[0] = selector.serialize();
    return out;
}

TextureDisplacementOptions coarse()
{
    TextureDisplacementOptions options;
    options.v2_refine_mm       = 1.f;
    options.v2_max_triangles_k = 0; // nothing is simplified
    return options;
}

BoundingBoxf3 box(const indexed_triangle_set &its) { return TriangleMesh(its).bounding_box(); }

bool is_box(const indexed_triangle_set &its, const Vec3d &min, const Vec3d &max)
{
    const BoundingBoxf3 b = box(its);
    return (b.min - min).norm() < 6e-3 && (b.max - max).norm() < 6e-3;
}

// every point is on one of the six planes of its box: no groove along the edges
bool has_straight_faces(const indexed_triangle_set &its)
{
    const BoundingBoxf3 b = box(its);
    for (const Vec3f &v : its.vertices) {
        bool on = false;
        for (int k = 0; k < 3; ++k)
            on |= std::abs(double(v[k]) - b.min[k]) < 6e-3 || std::abs(double(v[k]) - b.max[k]) < 6e-3;
        if (!on)
            return false;
    }
    return true;
}

} // namespace

TEST_CASE("A lifted cube is a larger cube", "[TextureLimits]")
{
    const TextureBake::TriSoup cube = TextureBake::to_soup(subdivide_mesh_uniform(its_make_cube(20., 20., 20.), 0.f, 3), {});
    const auto                 one  = [](const Vec3f &, const Vec3f &, const Vec3f &) { return 1.f; };
    TextureBake::DisplaceSettings settings;
    settings.amplitude          = DEPTH;
    settings.bottom_angle_limit = 0.f;
    TextureBake::DisplaceBounds bounds;
    bounds.max = Vec3f(20.f, 20.f, 20.f);

    const indexed_triangle_set sharp = TextureBake::to_indexed_triangle_set(TextureBake::apply_displacement(cube, one, settings, bounds));
    CHECK(is_box(sharp, Vec3d(-0.5, -0.5, -0.5), Vec3d(20.5, 20.5, 20.5)));
    CHECK(has_straight_faces(sharp));
    CHECK(its_num_open_edges(sharp) == 0);
    CHECK(std::abs(its_volume(sharp) - 21. * 21. * 21.) < 3.); // an edge is off by a few thousandths of a millimetre

    settings.sharp_edges = false; // as OrcaSlicer does it
    const indexed_triangle_set grooved = TextureBake::to_indexed_triangle_set(TextureBake::apply_displacement(cube, one, settings, bounds));
    CHECK_FALSE(has_straight_faces(grooved));
    CHECK(its_num_open_edges(grooved) == 0);

    // inwards it is a smaller cube
    settings.sharp_edges = true;
    settings.amplitude   = -DEPTH;
    const indexed_triangle_set smaller = TextureBake::to_indexed_triangle_set(TextureBake::apply_displacement(cube, one, settings, bounds));
    CHECK(is_box(smaller, Vec3d(0.5, 0.5, 0.5), Vec3d(19.5, 19.5, 19.5)));
    CHECK(has_straight_faces(smaller));
    CHECK(its_num_open_edges(smaller) == 0);
    CHECK(std::abs(its_volume(smaller) - 19. * 19. * 19.) < 3.);

    // with triangles smaller than the depth there is no room for that, but nothing may stick out of the old cube
    const TextureBake::TriSoup fine = TextureBake::to_soup(subdivide_mesh_uniform(its_make_cube(20., 20., 20.), 0.f, 6), {});
    const BoundingBoxf3        inside = box(TextureBake::to_indexed_triangle_set(TextureBake::apply_displacement(fine, one, settings, bounds)));
    CHECK(inside.min.minCoeff() > 0.1);
    CHECK(inside.max.maxCoeff() < 19.9);
}

TEST_CASE("Horizontal faces stay flat", "[TextureLimits]")
{
    const indexed_triangle_set                  cube   = its_make_cube(20., 20., 20.);
    const std::vector<TextureDisplacementLayer> layers = {white_layer()};
    const TextureDisplacementFacetsData         all    = paint(cube, [](const Vec3f &) { return true; });
    TextureDisplacementOptions                  options = coarse();
    options.top_limit_deg    = 10.f;
    options.bottom_limit_deg = 10.f;

    // top and bottom keep their height and grow with the sides
    const indexed_triangle_set sides = build_texture_displacement(cube, layers, all, options);
    CHECK(is_box(sides, Vec3d(-0.5, -0.5, 0.), Vec3d(20.5, 20.5, 20.)));
    CHECK(has_straight_faces(sides));
    CHECK(its_num_open_edges(sides) == 0);

    // the same as painting only the sides
    const indexed_triangle_set painted = build_texture_displacement(cube, layers, paint(cube, [](const Vec3f &n) { return std::abs(n.z()) < 0.5f; }), coarse());
    CHECK(is_box(painted, box(sides).min, box(sides).max));
    CHECK(painted.indices.size() == sides.indices.size());

    // what counts is how the part stands on the plate, also when it is mirrored
    for (const Transform3d &to_world : {Transform3d(Geometry::rotation_transform(Vec3d(PI / 2., 0., 0.))),
                                        Transform3d(Geometry::rotation_transform(Vec3d(PI / 2., 0., 0.)) * Geometry::scale_transform(Vec3d(-1., 1., 1.)))}) {
        const indexed_triangle_set turned = build_texture_displacement(cube, layers, all, options, {}, nullptr, to_world);
        CHECK(is_box(turned, Vec3d(-0.5, 0., -0.5), Vec3d(20.5, 20., 20.5)));
    }

    // only the top: the underside gets its texture, but nothing goes below the plate
    options.bottom_limit_deg = 0.f;
    CHECK(std::abs(box(build_texture_displacement(cube, layers, all, options)).max.z() - 20.) < 1e-3);
}

TEST_CASE("The angle of a face decides whether it stays flat", "[TextureLimits]")
{
    TextureDisplacementOptions options;
    const Vec3d slope(1., 0., 1.); // 45 degrees, upwards
    CHECK_FALSE(within_angle_limits(slope, options));
    options.top_limit_deg = 44.f;
    CHECK_FALSE(within_angle_limits(slope, options));
    options.top_limit_deg = 45.f;
    CHECK(within_angle_limits(slope, options));
    CHECK_FALSE(within_angle_limits(-slope, options));
    options.bottom_limit_deg = 45.f;
    CHECK(within_angle_limits(-slope, options));
    CHECK_FALSE(within_angle_limits(Vec3d::UnitX(), options));
    CHECK_FALSE(within_angle_limits(Vec3d::Zero(), options));
}

TEST_CASE("No point moves down", "[TextureLimits]")
{
    // an octahedron: half of its faces look down
    indexed_triangle_set its;
    its.vertices = {{10.f, 0.f, 10.f}, {0.f, 10.f, 10.f}, {-10.f, 0.f, 10.f}, {0.f, -10.f, 10.f}, {0.f, 0.f, 20.f}, {0.f, 0.f, 0.f}};
    its.indices  = {{0, 1, 4}, {1, 2, 4}, {2, 3, 4}, {3, 0, 4}, {1, 0, 5}, {2, 1, 5}, {3, 2, 5}, {0, 3, 5}};
    const TextureBake::TriSoup    soup = TextureBake::to_soup(subdivide_mesh_uniform(its, 0.f, 3), {});
    TextureBake::DisplaceSettings settings;
    settings.amplitude          = DEPTH;
    settings.bottom_angle_limit = 0.f;
    TextureBake::DisplaceBounds bounds;
    bounds.min = Vec3f(-10.f, -10.f, 0.f);
    bounds.max = Vec3f(10.f, 10.f, 20.f);
    const auto one   = [](const Vec3f &, const Vec3f &, const Vec3f &) { return 1.f; };
    const auto falls = [&soup](const TextureBake::TriSoup &moved) {
        float most = 0.f;
        for (size_t i = 0; i < soup.pos.size(); ++i)
            most = std::max(most, soup.pos[i].z() - moved.pos[i].z());
        return most;
    };
    CHECK(falls(TextureBake::apply_displacement(soup, one, settings, bounds)) > 0.2f);
    settings.no_downward_z = true;
    CHECK(falls(TextureBake::apply_displacement(soup, one, settings, bounds)) <= 0.f);
}

TEST_CASE("Edge fade works in the default bake", "[TextureLimits]")
{
    const indexed_triangle_set    cube  = its_make_cube(20., 20., 20.);
    const TextureDisplacementFacetsData top = paint(cube, [](const Vec3f &n) { return n.z() > 0.9f; });
    TextureDisplacementLayer      layer = white_layer();
    const auto height_at = [&](float x, float y) { // of the closest point on top, above the cube
        const indexed_triangle_set its = build_texture_displacement(cube, {layer}, top, coarse());
        float best = 1e9f, z = 0.f;
        for (const Vec3f &v : its.vertices)
            if (const float d = std::hypot(v.x() - x, v.y() - y); v.z() > 19.9f && d < best) {
                best = d;
                z    = v.z() - 20.f;
            }
        return z;
    };
    CHECK(std::abs(height_at(10.f, 10.f) - DEPTH) < 1e-3f);
    CHECK(std::abs(height_at(0.f, 10.f) - DEPTH) < 5e-3f);

    layer.edge_smoothing        = true;
    layer.edge_smoothing_amount = 0.5f; // evenly from the edge to the middle
    CHECK(height_at(10.f, 10.f) > 0.9f * DEPTH);
    CHECK(height_at(0.f, 10.f) < 0.02f * DEPTH);
    CHECK(std::abs(height_at(5.f, 10.f) - 0.5f * DEPTH) < 0.1f * DEPTH);

    layer.edge_smoothing_amount = 0.1f; // only a narrow band
    CHECK(std::abs(height_at(5.f, 10.f) - DEPTH) < 1e-3f);
    CHECK(height_at(0.f, 10.f) < 0.05f * DEPTH);
}

TEST_CASE("A second texture only moves the common edge of the first", "[TextureLimits]")
{
    const indexed_triangle_set cube  = subdivide_mesh_uniform(its_make_cube(20., 20., 20.), 0.f, 3);
    TextureDisplacementLayer   layer = white_layer();
    layer.edge_smoothing        = true; // a slope, so that the first relief is not just a plane
    layer.edge_smoothing_amount = 0.1f;
    const indexed_triangle_set first = build_texture_displacement(cube, {layer}, paint(cube, [](const Vec3f &n) { return n.z() > 0.9f; }), coarse());
    layer.edge_smoothing = false;
    const indexed_triangle_set second = build_texture_displacement(first, {layer}, paint(first, [](const Vec3f &n) { return n.y() < -0.9f; }), coarse());

    // The edge slides along the first relief, here a slope, until it meets the second face.
    size_t kept = 0, lost = 0, edge = 0, edge_lost = 0;
    for (const Vec3f &v : first.vertices) {
        if (v.z() < 19.99f)
            continue;
        const bool on_edge = v.y() < 1e-3f;
        float      best    = 1e9f;
        for (const Vec3f &w : second.vertices)
            best = std::min(best, (w - v).norm());
        ++(on_edge ? edge : kept);
        if (best > (on_edge ? 1.2f * DEPTH : 1e-3f))
            ++(on_edge ? edge_lost : lost);
    }
    CHECK(kept > 100);
    CHECK(lost == 0);
    CHECK(edge > 5);
    CHECK(edge_lost == 0);
    CHECK(its_num_open_edges(second) == 0);
}

TEST_CASE("The new texture settings are saved", "[TextureLimits]")
{
    TextureDisplacementOptions options;
    options.top_limit_deg    = 12.f;
    options.bottom_limit_deg = 7.f;
    options.no_downward_z    = true;
    options.sharp_edges      = false;
    const std::string json = texture_displacement_layers_to_json({}, options);
    std::vector<TextureDisplacementLayer> layers;
    TextureDisplacementOptions            loaded;
    REQUIRE(texture_displacement_layers_from_json(json, layers, loaded));
    CHECK(loaded.top_limit_deg == 12.f);
    CHECK(loaded.bottom_limit_deg == 7.f);
    CHECK(loaded.no_downward_z);
    CHECK_FALSE(loaded.sharp_edges);

    // a project of OrcaSlicer does not name them
    REQUIRE(texture_displacement_layers_from_json("{\"version\":1,\"options\":{},\"layers\":[]}", layers, loaded));
    CHECK(loaded.top_limit_deg == 0.f);
    CHECK(loaded.sharp_edges);
}
