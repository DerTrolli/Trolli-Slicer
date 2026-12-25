// Trolli Slicer: the ray cast without recursion must find the same hits as the search it replaces.
// From OrcaSlicer PR 17335 (tests/libslic3r/test_aabbindirect.cpp, https://github.com/OrcaSlicer/OrcaSlicer/pull/17335), AGPL-3.0.
#include <catch2/catch_test_macros.hpp>

#include <igl/Hit.h>

#include "libslic3r/AABBTreeIndirect.hpp"
#include "libslic3r/TriangleMesh.hpp"

#include <limits>
#include <random>
#include <utility>
#include <vector>

using namespace Slic3r;

namespace {

// The depth-first, left to right search intersect_ray_first_hit() used before.
template<typename RayIntersectorType, typename Scalar>
bool reference_first_hit(const RayIntersectorType &ray_intersector, size_t node_idx, Scalar min_t, igl::Hit &hit)
{
    const auto &node = ray_intersector.tree.node(node_idx);
    if (!AABBTreeIndirect::detail::ray_box_intersect_invdir(ray_intersector.origin, ray_intersector.invdir,
                                                            node.bbox.template cast<Scalar>(), Scalar(0), min_t))
        return false;
    if (node.is_leaf()) {
        auto   face = ray_intersector.faces[node.idx];
        double t, u, v;
        if (AABBTreeIndirect::detail::intersect_triangle(ray_intersector.origin, ray_intersector.dir,
                                                         ray_intersector.vertices[face(0)], ray_intersector.vertices[face(1)],
                                                         ray_intersector.vertices[face(2)], t, u, v, ray_intersector.eps) &&
            t > 0.) {
            hit = igl::Hit{int(node.idx), -1, float(u), float(v), float(t)};
            return true;
        }
        return false;
    }
    igl::Hit left_hit;
    igl::Hit right_hit;
    bool     left_ret = reference_first_hit(ray_intersector, node_idx * 2 + 1, min_t, left_hit);
    if (left_ret && left_hit.t < min_t) {
        min_t = left_hit.t;
        hit   = left_hit;
    } else
        left_ret = false;
    bool right_ret = reference_first_hit(ray_intersector, node_idx * 2 + 2, min_t, right_hit);
    if (right_ret && right_hit.t < min_t)
        hit = right_hit;
    else
        right_ret = false;
    return left_ret || right_ret;
}

// Faces of a unit cube, each split into n x n squares: many triangles in one plane that share edges, so a ray through an edge
// or a corner hits several of them at the same distance.
indexed_triangle_set grid_cube(int n)
{
    indexed_triangle_set its;
    for (int axis = 0; axis < 3; ++axis)
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) {
                    auto vertex = [&](int a, int b) {
                        Vec3f p;
                        p[axis]           = float(side);
                        p[(axis + 1) % 3] = float(a) / n;
                        p[(axis + 2) % 3] = float(b) / n;
                        its.vertices.emplace_back(p);
                        return int(its.vertices.size()) - 1;
                    };
                    const int v0 = vertex(i, j), v1 = vertex(i + 1, j), v2 = vertex(i + 1, j + 1), v3 = vertex(i, j + 1);
                    its.indices.emplace_back(v0, v1, v2);
                    its.indices.emplace_back(v0, v2, v3);
                }
    return its;
}

} // namespace

TEST_CASE("The first ray hit is the one of the depth-first search", "[AABBIndirect]")
{
    std::mt19937                           rng(42);
    std::uniform_real_distribution<double> coord(-1.5, 2.5);
    std::uniform_real_distribution<double> unit(-1., 1.);

    indexed_triangle_set soup;
    for (int i = 0; i < 300; ++i) {
        const Vec3f a(coord(rng), coord(rng), coord(rng));
        const int   base = int(soup.vertices.size());
        soup.vertices.emplace_back(a);
        soup.vertices.emplace_back(a + Vec3f(unit(rng), unit(rng), unit(rng)) * 0.5f);
        soup.vertices.emplace_back(a + Vec3f(unit(rng), unit(rng), unit(rng)) * 0.5f);
        soup.indices.emplace_back(base, base + 1, base + 2);
    }
    indexed_triangle_set single;
    single.vertices = {Vec3f(0.f, 0.f, 0.f), Vec3f(1.f, 0.f, 0.f), Vec3f(0.f, 1.f, 0.f)};
    single.indices.emplace_back(0, 1, 2);

    for (const indexed_triangle_set &mesh : {grid_cube(8), its_make_sphere(1., PI / 20.), soup, single}) {
        const auto tree = AABBTreeIndirect::build_aabb_tree_over_indexed_triangle_set(mesh.vertices, mesh.indices);
        REQUIRE(!tree.empty());

        // Directions with zero components make the inverse direction infinite. Origins on the grid, aimed along the axes or the
        // diagonals, put the rays through shared edges and corners.
        std::vector<std::pair<Vec3d, Vec3d>> rays;
        const Vec3d axis_dirs[] = {Vec3d(1., 0., 0.), Vec3d(-1., 0., 0.), Vec3d(0., 1., 0.), Vec3d(0., -1., 0.), Vec3d(0., 0., 1.), Vec3d(0., 0., -1.),
                                   Vec3d(1., 1., 0.).normalized(), Vec3d(1., 1., 1.).normalized(), Vec3d(-1., 0., 1.).normalized()};
        for (int i = -2; i <= 10; ++i)
            for (int j = -2; j <= 10; ++j)
                for (const Vec3d &dir : axis_dirs) {
                    rays.emplace_back(Vec3d(i / 8., j / 8., -1.) - dir * 2., dir);
                    rays.emplace_back(Vec3d(i / 8., j / 8., 0.) - dir * 2., dir); // in the plane of a face or on its corners
                }
        // Random rays aimed at random corners, so that most of them hit.
        std::uniform_int_distribution<size_t> vertex_idx(0, mesh.vertices.size() - 1);
        for (int i = 0; i < 20000; ++i) {
            const Vec3d origin(coord(rng), coord(rng), coord(rng));
            const Vec3d target = mesh.vertices[vertex_idx(rng)].cast<double>() + Vec3d(unit(rng), unit(rng), unit(rng)) * 0.01;
            if ((target - origin).squaredNorm() > 1e-6)
                rays.emplace_back(origin, (target - origin).normalized());
        }

        size_t hits = 0, mismatches = 0;
        for (const auto &ray : rays) {
            const Vec3d &origin = ray.first, &dir = ray.second;
            igl::Hit   hit{-1, -1, 0.f, 0.f, 0.f};
            const bool found = AABBTreeIndirect::intersect_ray_first_hit(mesh.vertices, mesh.indices, tree, origin, dir, hit);

            const AABBTreeIndirect::detail::RayIntersector<stl_vertex, stl_triangle_vertex_indices, AABBTreeIndirect::Tree<3, float>, Vec3d>
                       ray_intersector{mesh.vertices, mesh.indices, tree, origin, dir, Vec3d(dir.cwiseInverse()), 0.000001};
            igl::Hit   expected{-1, -1, 0.f, 0.f, 0.f};
            const bool expected_found = reference_first_hit(ray_intersector, size_t(0), std::numeric_limits<double>::infinity(), expected);

            hits += found;
            if (found != expected_found || (found && (hit.id != expected.id || hit.t != expected.t || hit.u != expected.u || hit.v != expected.v)))
                ++mismatches;
        }
        CHECK(hits > 1000);
        CHECK(mismatches == 0);
    }
}
