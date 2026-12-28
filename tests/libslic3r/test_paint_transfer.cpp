// Trolli Slicer: paint on a mesh that changed (PaintTransfer), in the cut tool, after a split, a subdivision and for a part
// that takes the place of another one. Everything is painted and read with the real TriangleSelector, so that a mistake in
// our reading and writing of its data can not hide itself.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/AABBTreeIndirect.hpp"
#include "libslic3r/CutUtils.hpp"
#include "libslic3r/Geometry.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/PaintTransfer.hpp"
#include "libslic3r/QuadricEdgeCollapse.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleMeshDeal.hpp"
#include "libslic3r/TriangleMeshSlicer.hpp"
#include "libslic3r/TriangleSelector.hpp"

#include <tbb/global_control.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <numeric>
#include <random>

using namespace Slic3r;

namespace {

using Data  = TriangleSelector::TriangleSplittingData;
using Areas = std::map<int, double>;

constexpr size_t COLORS = 2; // place of the colours in a PaintSet

// Bands across the mesh: up to `to` along the direction the state is `state`.
struct Band
{
    double to;
    int    state;
};
const std::vector<Band> BANDS{{4., 0}, {4.1, 1}, {7., 0}, {7.3, 2}, {9., 40}, {11., 0}, {11.5, 5}, {15., 3}, {17., 120}, {1e9, 0}};
const Vec3d             TILTED = Vec3d(0.31, 0.47, 0.83).normalized();

int state_at(const std::vector<Band> &bands, double position)
{
    for (const Band &band : bands)
        if (position < band.to)
            return band.state;
    return 0;
}

Data paint_bands(const TriangleMesh &mesh, const Vec3d &direction = TILTED, const std::vector<Band> &bands = BANDS, const Transform3d &trafo = Transform3d::Identity())
{
    TriangleSelector selector(mesh);
    const auto       marker = EnforcerBlockerType(200);
    for (int face = 0; face < int(mesh.its.indices.size()); ++face)
        selector.set_facet(face, marker);
    selector.bake_ramp(
        marker, trafo, 0.05f, [&](const Vec3f &p) { return direction.dot(p.cast<double>()); },
        [&](double position) {
            long long bin = 0;
            while (position >= bands[bin].to)
                ++bin;
            return bin;
        },
        [&](long long bin) { return EnforcerBlockerType(bands[bin].state); }, 50000000);
    return selector.serialize();
}

double area(const indexed_triangle_set &its)
{
    double sum = 0.;
    for (const auto &f : its.indices)
        sum += 0.5 * (its.vertices[f[1]] - its.vertices[f[0]]).cast<double>().cross((its.vertices[f[2]] - its.vertices[f[0]]).cast<double>()).norm();
    return sum;
}

// the painted facets of every state, as the real reader sees them
std::map<int, indexed_triangle_set> facets(const TriangleMesh &mesh, const Data &data)
{
    TriangleSelector selector(mesh);
    selector.deserialize(data);
    std::map<int, indexed_triangle_set> out;
    for (size_t state = 1; state < data.used_states.size(); ++state)
        if (data.used_states[state])
            out[int(state)] = selector.get_facets(EnforcerBlockerType(state));
    return out;
}

Areas areas(const TriangleMesh &mesh, const Data &data, const Transform3d &trafo = Transform3d::Identity())
{
    Areas out;
    for (auto &[state, its] : facets(mesh, data)) {
        its_transform(its, trafo);
        out[state] = area(its);
    }
    return out;
}

// what the real reader writes again must be the same bits
bool reads_back(const TriangleMesh &mesh, const Data &data)
{
    TriangleSelector selector(mesh);
    selector.deserialize(data);
    return selector.serialize() == data;
}

// `thin`: tolerance for states whose area is a thin line (state 1)
bool same_areas(const char *what, const Areas &a, const Areas &b, double tolerance, double thin = 0.1)
{
    bool ok = true;
    for (const auto &[state, expected] : a) {
        const double got   = b.count(state) ? b.at(state) : 0.;
        const double share = expected > 0. ? (got - expected) / expected : 0.;
        const bool   good  = std::abs(share) <= (state == 1 ? thin : tolerance);
        std::printf("      %s: state %d %.3f -> %.3f mm2 (%+.2f %%)%s\n", what, state, expected, got, 100. * share, good ? "" : "  <<<");
        ok &= good;
    }
    for (const auto &[state, got] : b)
        if (a.count(state) == 0) {
            std::printf("      %s: state %d appeared, %.3f mm2\n", what, state, got);
            ok = false;
        }
    return ok;
}

Areas sum(const Areas &a, const Areas &b)
{
    Areas out = a;
    for (const auto &[state, value] : b)
        out[state] += value;
    return out;
}

struct Halves
{
    TriangleMesh     upper, lower;
    std::vector<int> upper_sources, lower_sources;
};

// cut at z = 0 after `trafo`
indexed_triangle_set moved(indexed_triangle_set its, const Transform3d &trafo)
{
    its_transform(its, trafo);
    return its;
}

Halves cut(const indexed_triangle_set &its)
{
    Halves               out;
    indexed_triangle_set upper, lower;
    cut_mesh(its, 0.f, &upper, &lower, true, &out.upper_sources, &out.lower_sources);
    out.upper = TriangleMesh(upper);
    out.lower = TriangleMesh(lower);
    return out;
}

// the painted area above z = 0, by cutting the painted facets themselves
Areas areas_above(const TriangleMesh &mesh, const Data &data, const Transform3d &trafo)
{
    Areas out;
    for (auto &[state, its] : facets(mesh, data)) {
        indexed_triangle_set upper, lower;
        cut_mesh(moved(its, trafo), 0.f, &upper, &lower, false);
        if (const double a = area(upper); a > 1e-6)
            out[state] = a;
    }
    return out;
}

// largest distance of a new triangle from the plane of the one it comes from
double distance_from_parents(const indexed_triangle_set &old_its, const indexed_triangle_set &its, const std::vector<int> &sources)
{
    double worst = 0.;
    for (size_t i = 0; i < its.indices.size(); ++i) {
        if (sources[i] < 0)
            continue;
        const auto &q = old_its.indices[sources[i]];
        const Vec3d a = old_its.vertices[q[0]].cast<double>();
        const Vec3d n = (old_its.vertices[q[1]].cast<double>() - a).cross(old_its.vertices[q[2]].cast<double>() - a);
        if (n.norm() < 1e-9)
            continue;
        const auto &f = its.indices[i];
        const Vec3d c = ((its.vertices[f[0]] + its.vertices[f[1]] + its.vertices[f[2]]) / 3.f).cast<double>();
        worst         = std::max(worst, std::abs(n.normalized().dot(c - a)));
    }
    return worst;
}

PaintSet only_colors(const Data &data)
{
    PaintSet set;
    set[COLORS] = data;
    return set;
}

// share of the middle of the 0.1 mm line that is still painted, on the triangles that `counts` (by their centre)
double line_kept(const TriangleMesh &mesh, const Data &data, const Vec3d &direction, double position, const std::function<bool(const Vec3d &)> &counts = {})
{
    const auto                 painted = facets(mesh, data);
    const indexed_triangle_set empty;
    const indexed_triangle_set &line = painted.count(1) ? painted.at(1) : empty;
    int hit = 0, all = 0;
    for (const auto &f : mesh.its.indices) {
        const Vec3d t[3] = {mesh.its.vertices[f[0]].cast<double>(), mesh.its.vertices[f[1]].cast<double>(), mesh.its.vertices[f[2]].cast<double>()};
        if (counts && !counts((t[0] + t[1] + t[2]) / 3.))
            continue;
        Vec3d       ends[3];
        int         n = 0;
        for (int k = 0; k < 3 && n < 2; ++k) {
            const double a = direction.dot(t[k]) - position, b = direction.dot(t[(k + 1) % 3]) - position;
            if ((a < 0.) != (b < 0.))
                ends[n++] = t[k] + (t[(k + 1) % 3] - t[k]) * (a / (a - b));
        }
        if (n < 2 || (ends[1] - ends[0]).norm() < 0.2)
            continue;
        for (int i = 1; i < 60; ++i) {
            const Vec3d p = ends[0] + (ends[1] - ends[0]) * (i / 60.);
            ++all;
            for (const auto &g : line.indices) {
                const Vec3d a = line.vertices[g[0]].cast<double>(), b = line.vertices[g[1]].cast<double>(), c = line.vertices[g[2]].cast<double>();
                const Vec3d normal = (b - a).cross(c - a).normalized();
                if (std::abs(normal.dot(p - a)) < 1e-3 && normal.dot((b - a).cross(p - a)) > -1e-4 && normal.dot((c - b).cross(p - b)) > -1e-4 &&
                    normal.dot((a - c).cross(p - c)) > -1e-4) {
                    ++hit;
                    break;
                }
            }
        }
    }
    return all == 0 ? 0. : double(hit) / all;
}

Transform3d plane(const Vec3d &normal, const Vec3d &point) // maps the plane to z = 0
{
    Transform3d out = Transform3d::Identity();
    out.linear()    = Eigen::Quaterniond::FromTwoVectors(normal, Vec3d::UnitZ()).toRotationMatrix();
    out.translation() = -(out.linear() * point);
    return out;
}

void set_paint(ModelVolume &volume, PaintSet set) { apply_paint(volume, std::move(set)); }

ModelObject *add_object(Model &model)
{
    ModelObject *object = model.add_object();
    object->add_instance();
    return object;
}

ModelVolume *add_painted_cube(ModelObject &object, const Vec3d &offset = Vec3d::Zero(), const std::vector<Band> &bands = BANDS)
{
    ModelVolume *volume = object.add_volume(make_cube(20., 20., 20.), false);
    volume->config.set("extruder", 1);
    PaintSet paint;
    paint[0] = paint_bands(volume->mesh(), Vec3d::UnitZ(), {{8., 0}, {12., 1}, {1e9, 2}});
    paint[1] = paint_bands(volume->mesh(), Vec3d::UnitX(), {{8., 0}, {10., 2}, {1e9, 0}});
    paint[COLORS] = paint_bands(volume->mesh(), TILTED, bands);
    paint[3] = paint_bands(volume->mesh(), Vec3d::UnitY(), {{15., 1}, {1e9, 0}});
    paint[FIRST_TEXTURE_PAINT + 2] = paint_bands(volume->mesh(), Vec3d::UnitX(), {{6., 1}, {1e9, 0}}); // the area of a texture
    set_paint(*volume, std::move(paint));
    volume->texture_displacement_layers.resize(1);
    volume->texture_displacement_layers.front().slot = 2;
    volume->set_offset(offset);
    return volume;
}

std::array<const Data *, PAINT_KINDS> all_kinds(const ModelVolume &v)
{
    std::array<const Data *, PAINT_KINDS> out{&v.supported_facets.get_data(), &v.seam_facets.get_data(), &v.mmu_segmentation_facets.get_data(),
                                              &v.fuzzy_skin_facets.get_data()};
    for (size_t i = FIRST_TEXTURE_PAINT; i < PAINT_KINDS; ++i)
        out[i] = &v.texture_displacement_facet(int(i - FIRST_TEXTURE_PAINT)).get_data();
    return out;
}

// of one kind on all parts of these objects, in millimeters on the bed
Areas areas_of(const ModelObjectPtrs &objects, size_t kind)
{
    Areas out;
    for (const ModelObject *object : objects)
        for (const ModelVolume *volume : object->volumes)
            out = sum(out, areas(volume->mesh(), *all_kinds(*volume)[kind], object->instances.front()->get_transformation().get_matrix_no_offset() * volume->get_matrix()));
    return out;
}

bool nothing_painted(const ModelObjectPtrs &objects)
{
    return std::all_of(objects.begin(), objects.end(), [](const ModelObject *object) {
        return std::none_of(object->volumes.begin(), object->volumes.end(), [](const ModelVolume *volume) { return has_paint(*volume); });
    });
}

constexpr auto BOTH = ModelObjectCutAttribute::KeepUpper | ModelObjectCutAttribute::KeepLower;

Transform3d tilted_cut() // through the middle of the cube
{
    return Geometry::translation_transform(Vec3d(10., 10., 10.3)) * Geometry::rotation_transform(Vec3d(0.25, -0.15, 0.4));
}

} // namespace

TEST_CASE("Paint transfer: the same mesh keeps the same bits", "[PaintTransfer]")
{
    const TriangleMesh cube = make_cube(20., 20., 20.);
    for (int state : {1, 2, 3, 17, 18, 33, 120, 255}) {
        const Data data = paint_bands(cube, TILTED, {{5., 0}, {9.3, state}, {1e9, 0}});
        std::vector<int> parents(cube.its.indices.size());
        std::iota(parents.begin(), parents.end(), 0);
        const PaintSource source(cube.its, only_colors(data));
        PaintTransferStats stats;
        CHECK(transfer_paint(source, cube.its, &parents, {}, &stats)[COLORS] == data);
        CHECK(transfer_paint(source, cube.its, nullptr)[COLORS] == data);
        CHECK(std::abs(stats.area_before[COLORS] - areas(cube, data)[state]) < 1e-3);
        CHECK(std::abs(stats.area_after[COLORS] - stats.area_before[COLORS]) < 1e-6);
    }
}

TEST_CASE("Paint transfer: tilted cut", "[PaintTransfer]")
{
    const TriangleMesh cube  = make_cube(20., 20., 20.);
    const Data         data  = paint_bands(cube);
    const Transform3d  trafo = plane(Vec3d(0.3, -0.2, 0.93).normalized(), Vec3d(10., 10., 10.));
    const Halves       parts = cut(moved(cube.its, trafo));
    REQUIRE(parts.upper_sources.size() == parts.upper.its.indices.size());
    REQUIRE(parts.lower_sources.size() == parts.lower.its.indices.size());
    CHECK(std::count(parts.upper_sources.begin(), parts.upper_sources.end(), -1) > 0);

    const PaintSource source(moved(cube.its, trafo), only_colors(data));
    PaintTransferStats stats;
    const Data        upper = transfer_paint(source, parts.upper.its, &parts.upper_sources, {}, &stats)[COLORS];
    const Data        lower = transfer_paint(source, parts.lower.its, &parts.lower_sources)[COLORS];
    CHECK(reads_back(parts.upper, upper));
    CHECK(reads_back(parts.lower, lower));
    CHECK(same_areas("upper half", areas_above(cube, data, trafo), areas(parts.upper, upper), 0.02));
    CHECK(same_areas("both halves", areas(cube, data), sum(areas(parts.upper, upper), areas(parts.lower, lower)), 0.01));

    // the new surface has no paint, and the sum of the statistics is what the reader sees
    for (const auto &face : upper.triangles_to_split)
        CHECK(parts.upper_sources[face.triangle_idx] >= 0);
    double painted = 0.;
    for (const auto &[state, a] : areas(parts.upper, upper))
        painted += a;
    CHECK(std::abs(painted - stats.area_after[COLORS]) < 0.01);
    CHECK_FALSE(stats.truncated);

    const Vec3d direction = trafo.linear() * TILTED;
    CHECK(line_kept(parts.upper, upper, direction, 4.05 + direction.dot(trafo.translation())) + line_kept(parts.lower, lower, direction, 4.05 + direction.dot(trafo.translation())) > 0.999);
}

TEST_CASE("Paint transfer: eight cuts in a row", "[PaintTransfer]")
{
    TriangleMesh mesh  = make_cube(20., 20., 20.);
    Data         data  = paint_bands(mesh, TILTED, {{7., 0}, {7.1, 1}, {8., 0}, {9., 2}, {22., 0}, {26., 40}, {1e9, 0}});
    const size_t bits  = data.bitstream.size();
    for (int i = 0; i < 8; ++i) {
        const double      angle  = 0.8 * i;
        const Vec3d       normal = Vec3d(std::cos(angle), std::sin(angle), 0.4 * std::sin(3. * angle)).normalized();
        const Transform3d trafo  = plane(normal, Vec3d(10., 10., 10.) - 7.5 * normal);
        const Halves      parts  = cut(moved(mesh.its, trafo));
        const PaintSource source(moved(mesh.its, trafo), only_colors(data));
        const Areas       before = areas_above(mesh, data, trafo);
        const Data        after  = transfer_paint(source, parts.upper.its, &parts.upper_sources)[COLORS];
        CHECK(same_areas("cut", before, areas(parts.upper, after), 0.005, 0.05));
        // back to where the cube was
        mesh = TriangleMesh(moved(parts.upper.its, trafo.inverse()));
        data = after;
    }
    std::printf("      %zu bits of paint, %zu after eight cuts\n", bits, data.bitstream.size());
    // the new surfaces of the cuts never had a line
    const double kept = line_kept(mesh, data, TILTED, 7.05, [](const Vec3d &p) { return (p - Vec3d(10., 10., 10.)).cwiseAbs().maxCoeff() > 9.999; });
    std::printf("      %.4f of the line is left\n", kept);
    CHECK(kept > 0.999);
}

TEST_CASE("Paint transfer: every new triangle of a cut lies in its source", "[PaintTransfer]")
{
    // Planes through many vertices and right next to them: the cut then removes triangles that have no area.
    std::mt19937 random(7);
    for (double fa : {PI / 6., PI / 20., PI / 45.}) {
        const indexed_triangle_set sphere = its_make_sphere(10., fa);
        for (int i = 0; i < 40; ++i) {
            const Vec3f  p      = sphere.vertices[random() % sphere.vertices.size()];
            const double nudge  = i % 4 == 0 ? 0. : (i % 4 == 1 ? 0.0001 : i % 4 == 2 ? -0.0001 : 0.00005);
            const Vec3d  normal = i % 3 == 0 ? Vec3d::UnitZ() : Vec3d(double(random() % 100) - 50., double(random() % 100) - 50., 10.).normalized();
            const indexed_triangle_set its = moved(sphere, plane(normal, p.cast<double>() + nudge * normal));
            const Halves parts = cut(its);
            REQUIRE(parts.upper_sources.size() == parts.upper.its.indices.size());
            REQUIRE(parts.lower_sources.size() == parts.lower.its.indices.size());
            CHECK(distance_from_parents(its, parts.upper.its, parts.upper_sources) < 0.005);
            CHECK(distance_from_parents(its, parts.lower.its, parts.lower_sources) < 0.005);
        }
    }
}

TEST_CASE("Paint transfer: cut_mesh gives the same mesh with and without sources", "[PaintTransfer]")
{
    const indexed_triangle_set its = moved(its_make_sphere(10., PI / 30.), plane(Vec3d(0.2, 0.5, 0.8).normalized(), Vec3d(1., 0., 2.)));
    indexed_triangle_set       upper, lower;
    cut_mesh(its, 0.f, &upper, &lower);
    const Halves parts = cut(its);
    CHECK(upper.indices == parts.upper.its.indices);
    CHECK(upper.vertices == parts.upper.its.vertices);
    CHECK(lower.indices == parts.lower.its.indices);
    CHECK(lower.vertices == parts.lower.its.vertices);
}

TEST_CASE("Paint transfer: another mesh of the same surface", "[PaintTransfer]")
{
    const TriangleMesh cube = make_cube(20., 20., 20.);
    const Data         data = paint_bands(cube);
    const PaintSource  source(cube.its, only_colors(data));

    // the same cube with a grid of triangles on each side
    indexed_triangle_set fine;
    for (const auto &f : cube.its.indices) {
        const Vec3f a = cube.its.vertices[f[0]], b = cube.its.vertices[f[1]], c = cube.its.vertices[f[2]];
        const int   N = 7, base = int(fine.vertices.size());
        auto        id = [&](int i, int j) { return base + i * (N + 1) - i * (i - 1) / 2 + j; };
        for (int i = 0; i <= N; ++i)
            for (int j = 0; j <= N - i; ++j)
                fine.vertices.emplace_back(a + (b - a) * (float(i) / N) + (c - a) * (float(j) / N));
        for (int i = 0; i < N; ++i)
            for (int j = 0; j < N - i; ++j) {
                fine.indices.emplace_back(id(i, j), id(i + 1, j), id(i, j + 1));
                if (j < N - i - 1)
                    fine.indices.emplace_back(id(i + 1, j), id(i + 1, j + 1), id(i, j + 1));
            }
    }
    const TriangleMesh fine_mesh(fine);
    const Data         on_fine = transfer_paint(source, fine, nullptr)[COLORS];
    CHECK(reads_back(fine_mesh, on_fine));
    CHECK(same_areas("grid", areas(cube, data), areas(fine_mesh, on_fine), 0.02));
    CHECK(line_kept(fine_mesh, on_fine, TILTED, 4.05) > 0.999);

    // 50 mm away: nothing
    PaintTransferStats stats;
    CHECK(transfer_paint(source, moved(fine, Geometry::translation_transform(Vec3d(50., 0., 0.))), nullptr, {}, &stats)[COLORS].triangles_to_split.empty());
    CHECK(stats.area_after[COLORS] == 0.);
    CHECK(stats.area_before[COLORS] > 100.);

    // a round part with 24 sides against one with 96, up to 0.086 mm apart
    const TriangleMesh rough = make_cylinder(10., 20., 2. * PI / 24.), smooth = make_cylinder(10., 20., 2. * PI / 96.);
    const Data         on_rough = paint_bands(rough, Vec3d::UnitZ(), {{5., 0}, {8., 4}, {1e9, 0}});
    const Data         on_smooth = transfer_paint(PaintSource(rough.its, only_colors(on_rough)), smooth.its, nullptr)[COLORS];
    CHECK(reads_back(smooth, on_smooth));
    CHECK(same_areas("24 to 96 sides", areas(rough, on_rough), areas(smooth, on_smooth), 0.02));

    // A part that is painted all over stays that: a gap would print with the filament of the part.
    const auto painted_all_over = [](const TriangleMesh &mesh, const Data &data) { return data.triangles_to_split.size() == mesh.its.indices.size() && !data.used_states[0]; };
    const std::vector<Band> all_over{{5., 3}, {8., 4}, {1e9, 7}};
    CHECK(painted_all_over(smooth, transfer_paint(PaintSource(rough.its, only_colors(paint_bands(rough, Vec3d::UnitZ(), all_over))), smooth.its, nullptr)[COLORS]));
    CHECK(painted_all_over(rough, transfer_paint(PaintSource(smooth.its, only_colors(paint_bands(smooth, Vec3d::UnitZ(), all_over))), rough.its, nullptr)[COLORS]));

    // a wall of 0.2 mm, painted on the front only: nothing arrives on the back
    const TriangleMesh wall(its_make_cube(20., 0.2, 20.));
    indexed_triangle_set turned = wall.its;
    for (auto &f : turned.indices)
        std::rotate(f.data(), f.data() + 1, f.data() + 3);
    TriangleSelector selector(wall);
    for (int face = 0; face < int(wall.its.indices.size()); ++face) {
        const auto &f = wall.its.indices[face];
        if (wall.its.vertices[f[0]].y() + wall.its.vertices[f[1]].y() + wall.its.vertices[f[2]].y() < 0.01f)
            selector.set_facet(face, EnforcerBlockerType::Extruder3);
    }
    const Data front = selector.serialize();
    REQUIRE(front.triangles_to_split.size() == 2);
    const Data arrived = transfer_paint(PaintSource(wall.its, only_colors(front)), turned, nullptr)[COLORS];
    CHECK(same_areas("thin wall", areas(wall, front), areas(TriangleMesh(turned), arrived), 1e-6));
    CHECK(arrived.triangles_to_split.size() == 2);
}

TEST_CASE("Paint transfer: any number of threads gives the same bits", "[PaintTransfer]")
{
    const TriangleMesh sphere = make_sphere(20., PI / 90.), other = make_sphere(20., PI / 101.);
    const PaintSource  source(sphere.its, only_colors(paint_bands(sphere, TILTED, {{-5., 0}, {-4., 3}, {2., 0}, {2.1, 1}, {1e9, 20}})));
    Data one;
    {
        tbb::global_control control(tbb::global_control::max_allowed_parallelism, 1);
        one = transfer_paint(source, other.its, nullptr)[COLORS];
    }
    CHECK(one == transfer_paint(source, other.its, nullptr)[COLORS]);
    CHECK(reads_back(other, one));
}

TEST_CASE("Paint transfer: 1.5 million triangles", "[PaintTransfer]")
{
    using Clock  = std::chrono::steady_clock;
    auto seconds = [](Clock::time_point since) { return std::chrono::duration<double>(Clock::now() - since).count(); };
    const TriangleMesh sphere(its_make_sphere(40., PI / 612.)), other(its_make_sphere(40., PI / 600.));
    std::vector<Band>  stripes;
    for (int i = 0; i < 26; ++i)
        stripes.push_back({-40. + 3.1 * (i + 1), i % 4 == 0 ? 0 : i % 4 + (i % 7 == 0 ? 20 : 0)});
    stripes.push_back({1e9, 0});
    const Data        data = paint_bands(sphere, Vec3d::UnitZ(), stripes);
    const Transform3d trafo = plane(Vec3d(1., 0.2, 0.3).normalized(), Vec3d(3., 0., 0.));

    auto         start = Clock::now();
    const Halves parts = cut(moved(sphere.its, trafo));
    const double cutting = seconds(start);
    start              = Clock::now();
    const Data on_half = transfer_paint(PaintSource(moved(sphere.its, trafo), only_colors(data)), parts.upper.its, &parts.upper_sources)[COLORS];
    const double by_cut = seconds(start);
    start               = Clock::now();
    const Data   on_other = transfer_paint(PaintSource(sphere.its, only_colors(data)), other.its, nullptr)[COLORS];
    const double by_search = seconds(start);
    std::printf("      %zu triangles, %zu bits: cut %.2f s, its paint %.2f s, other mesh %.2f s\n", sphere.its.indices.size(), data.bitstream.size(), cutting, by_cut, by_search);
    // far more than on a busy machine
    CHECK(by_cut < 60.);
    CHECK(by_search < 120.);
    CHECK(same_areas("half", areas_above(sphere, data, trafo), areas(parts.upper, on_half), 0.001));
    CHECK(same_areas("other mesh", areas(sphere, data), areas(other, on_other), 0.01));
}

// a sign: two triangles on each side with everything painted on them, so all the work is in a few triangles
TEST_CASE("Paint transfer: cut through large triangles", "[PaintTransfer]")
{
    const TriangleMesh plate = make_cube(120., 120., 5.);
    std::vector<Band>  stripes;
    for (double at = 4.; at < 400.; at += 4.)
        stripes.push_back({at, int(stripes.size() % 3) + 2});
    stripes.push_back({1e9, 0});
    const Data        data  = paint_bands(plate, Vec3d(0.6, 0.8, 0.), stripes);
    const Transform3d trafo = plane(Vec3d(1., 0.3, 0.).normalized(), Vec3d(60., 60., 2.5));
    const PaintSource source(moved(plate.its, trafo), only_colors(data));
    const Halves      parts = cut(source.mesh());

    const auto start = std::chrono::steady_clock::now();
    const Data upper = transfer_paint(source, parts.upper.its, &parts.upper_sources)[COLORS];
    const Data lower = transfer_paint(source, parts.lower.its, &parts.lower_sources)[COLORS];
    std::printf("      %zu bits, %zu after the cut, %.2f s\n", data.bitstream.size(), upper.bitstream.size() + lower.bitstream.size(),
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    CHECK(double(upper.bitstream.size() + lower.bitstream.size()) < 1.6 * double(data.bitstream.size()));
    CHECK(same_areas("plate", areas(plate, data), sum(areas(parts.upper, upper), areas(parts.lower, lower)), 0.002));
    CHECK(same_areas("upper half", areas_above(plate, data, trafo), areas(parts.upper, upper), 0.002));
    CHECK(reads_back(parts.upper, upper));
    tbb::global_control control(tbb::global_control::max_allowed_parallelism, 1);
    CHECK(upper == transfer_paint(source, parts.upper.its, &parts.upper_sources)[COLORS]);
}

TEST_CASE("Paint transfer: damaged data does not crash", "[PaintTransfer]")
{
    const TriangleMesh cube = make_cube(20., 20., 20.);
    const Data         data = paint_bands(cube);
    const Halves       parts = cut(moved(cube.its, plane(TILTED, Vec3d(10., 10., 10.))));
    std::mt19937       random(3);
    for (int i = 0; i < 200; ++i) {
        Data broken = data;
        if (i % 2 == 0)
            broken.bitstream.resize(random() % broken.bitstream.size());
        for (int k = 0; k < i % 7; ++k)
            if (!broken.bitstream.empty())
                broken.bitstream[random() % broken.bitstream.size()].flip();
        if (i % 5 == 0)
            broken.triangles_to_split.emplace_back(500, 0);
        if (i % 11 == 0)
            broken.triangles_to_split.front().bitstream_start_idx = int(broken.bitstream.size()) + 5;
        const PaintSource source(cube.its, only_colors(broken));
        const Data by_parent = transfer_paint(source, parts.upper.its, &parts.upper_sources)[COLORS];
        const Data by_search = transfer_paint(source, moved(cube.its, Geometry::translation_transform(Vec3d(0.01, 0., 0.))), nullptr)[COLORS];
        CHECK(reads_back(parts.upper, by_parent));
        CHECK(reads_back(cube, by_search));
    }
}

TEST_CASE("Paint transfer: joined meshes", "[PaintTransfer]")
{
    const TriangleMesh a = make_cube(20., 20., 20.), b = make_sphere(5., PI / 20.);
    const Data on_a = paint_bands(a), on_b = paint_bands(b, Vec3d::UnitX(), {{0., 0}, {2., 7}, {1e9, 0}});
    TriangleMesh both = a;
    Data         joined = on_a;
    append_paint(joined, on_b, int(both.its.indices.size()));
    both.merge(b);
    CHECK(reads_back(both, joined));
    CHECK(same_areas("joined", sum(areas(a, on_a), areas(b, on_b)), areas(both, joined), 1e-5, 1e-5));
}

TEST_CASE("Cut keeps paint: plane", "[PaintTransfer][Cut]")
{
    Model        model;
    ModelObject *object = add_object(model);
    ModelVolume *cube   = add_painted_cube(*object);
    ModelVolume *second = add_painted_cube(*object, Vec3d(25., 0., 0.), {{6., 9}, {1e9, 0}});
    (void) cube;
    (void) second;
    std::array<Areas, PAINT_KINDS> before;
    for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
        before[kind] = areas_of(model.objects, kind);

    for (bool as_parts : {false, true}) {
        ModelObjectCutAttributes attributes = BOTH;
        if (as_parts)
            attributes = attributes | ModelObjectCutAttribute::KeepAsParts;
        Cut                    with(object, 0, tilted_cut(), attributes | ModelObjectCutAttribute::KeepPaint);
        const ModelObjectPtrs &kept = with.perform_with_plane();
        Cut                    without(object, 0, tilted_cut(), attributes);
        const ModelObjectPtrs &dropped = without.perform_with_plane();
        REQUIRE(kept.size() == (as_parts ? 1 : 2));
        REQUIRE(kept.size() == dropped.size());
        for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
            CHECK(same_areas(as_parts ? "to parts" : "to objects", before[kind], areas_of(kept, kind), 0.01));
        CHECK(nothing_painted(dropped));
        for (size_t i = 0; i < kept.size(); ++i) {
            REQUIRE(kept[i]->volumes.size() == dropped[i]->volumes.size());
            for (size_t k = 0; k < kept[i]->volumes.size(); ++k) {
                CHECK(kept[i]->volumes[k]->mesh().its.indices == dropped[i]->volumes[k]->mesh().its.indices);
                CHECK(kept[i]->volumes[k]->mesh().its.vertices == dropped[i]->volumes[k]->mesh().its.vertices);
                for (const Data *data : all_kinds(*kept[i]->volumes[k]))
                    CHECK(reads_back(kept[i]->volumes[k]->mesh(), *data));
            }
        }
        // the object that was cut is untouched
        CHECK(same_areas("source", before[COLORS], areas_of(model.objects, COLORS), 1e-9, 1e-9));
    }
}

TEST_CASE("Cut keeps paint: scaled, turned and mirrored part", "[PaintTransfer][Cut]")
{
    for (const Vec3d &mirror : {Vec3d(1., 1., 1.), Vec3d(-1., 1., 1.)}) {
        Model        model;
        ModelObject *object = add_object(model);
        ModelVolume *cube   = add_painted_cube(*object);
        cube->set_transformation(Geometry::translation_transform(Vec3d(3., 1., 0.)) * Geometry::rotation_transform(Vec3d(0.2, 0.1, 0.7)) *
                                 Geometry::scale_transform(mirror.cwiseProduct(Vec3d(1.5, 0.8, 1.1))));
        object->instances.front()->set_transformation(Geometry::Transformation(Geometry::rotation_transform(Vec3d(0., 0., 0.5)) * Geometry::scale_transform(1.3)));
        const BoundingBoxf3 box = object->instance_bounding_box(0);
        const Transform3d   matrix = Geometry::translation_transform(box.center()) * Geometry::rotation_transform(Vec3d(0.3, 0.2, 0.));
        Cut                 with(object, 0, matrix, BOTH | ModelObjectCutAttribute::KeepPaint);
        const ModelObjectPtrs &kept = with.perform_with_plane();
        REQUIRE(kept.size() == 2);
        for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
            CHECK(same_areas(mirror.x() < 0. ? "mirrored" : "scaled", areas_of(model.objects, kind), areas_of(kept, kind), 0.01));
    }
}

TEST_CASE("Cut keeps paint: by contour, and with a dowel", "[PaintTransfer][Cut]")
{
    for (bool dowel : {false, true})
        for (bool keep : {true, false}) {
            Model        model;
            ModelObject *object = add_object(model);
            object->config.set("extruder", 1);
            add_painted_cube(*object)->config.set("extruder", 3);
            const Areas before = areas_of(model.objects, COLORS);

            // as GLGizmoCut3D::PartSelection does it
            const auto keep_paint = keep ? ModelObjectCutAttributes(ModelObjectCutAttribute::KeepPaint) : ModelObjectCutAttributes();
            Cut        preview(object, 0, tilted_cut(), BOTH | ModelObjectCutAttribute::KeepAsParts | keep_paint);
            Model      parts_model;
            ModelObject *parts_object = parts_model.add_object(*preview.perform_with_plane().front());
            for (int i = int(parts_object->volumes.size()) - 1; i >= 0; --i)
                if (parts_object->volumes[i]->is_splittable())
                    parts_object->volumes[i]->split(1, keep);
            std::vector<Cut::Part> parts;
            for (const ModelVolume *volume : parts_object->volumes)
                parts.push_back({volume->is_from_upper(), false});
            REQUIRE(parts.size() == 2);
            if (dowel) {
                ModelVolume *connector = parts_object->add_volume(make_cylinder(2., 6., PI / 20.), false);
                connector->set_type(ModelVolumeType::NEGATIVE_VOLUME);
                connector->cut_info = ModelVolume::CutInfo(CutConnectorType::Dowel, 0.1f, 0.1f);
                connector->set_offset(Vec3d(10., 10., 7.));
            }
            Cut cut(parts_object, 0, tilted_cut(), BOTH | keep_paint | only_if(dowel, ModelObjectCutAttribute::CreateDowels));
            const ModelObjectPtrs &objects = cut.perform_by_contour(parts, dowel ? 1 : 0);
            REQUIRE(objects.size() == (dowel ? 3 : 2));
            if (keep)
                CHECK(same_areas(dowel ? "with a dowel" : "by contour", before, areas_of(objects, COLORS), 0.01));
            else
                CHECK(nothing_painted(objects));
            if (dowel) {
                CHECK(nothing_painted({objects.back()}));
                CHECK(objects.back()->volumes.front()->extruder_id() == (keep ? 3 : 1));
            }
            for (const ModelObject *result : objects)
                for (const ModelVolume *volume : result->volumes)
                    for (const Data *data : all_kinds(*volume))
                        CHECK(reads_back(volume->mesh(), *data));
        }
}

TEST_CASE("Cut keeps paint: grooves", "[PaintTransfer][Cut]")
{
    for (int count : {1, 3}) {
        Model        model;
        ModelObject *object = add_object(model);
        add_painted_cube(*object);
        const Areas before = areas_of(model.objects, COLORS);
        Cut::Groove groove;
        groove.depth           = 3.f;
        groove.width           = count == 1 ? 6.f : 2.f;
        groove.flaps_angle     = float(PI) / 3.f;
        groove.angle           = 0.f;
        groove.depth_tolerance = 0.1f;
        groove.width_tolerance = 0.1f;
        for (bool keep : {true, false}) {
            Cut cut(object, 0, Geometry::translation_transform(Vec3d(10., 10., 10.)), BOTH | only_if(keep, ModelObjectCutAttribute::KeepPaint));
            const ModelObjectPtrs &objects = cut.perform_with_groove(groove, Transform3d::Identity(), count, 1.f, 20.f);
            REQUIRE(objects.size() == 2);
            if (keep)
                // the gap of 0.1 mm takes a little away
                CHECK(same_areas(count == 1 ? "one groove" : "three grooves", before, areas_of(objects, COLORS), 0.05, 0.15));
            else
                CHECK(nothing_painted(objects));
        }
    }
}

TEST_CASE("Cut: connectors get the filament of their part and no paint", "[PaintTransfer][Cut]")
{
    struct Case
    {
        const char *name;
        double      turned, scale;
        double      plug, dowel; // place of the connector along the two parts
    };
    for (const Case &c : {Case{"plain", 0., 1., 10., 35.}, Case{"turned", PI / 2., 1., 10., 35.}, Case{"turned, other way round", PI / 2., 1., 35., 10.},
                          Case{"scaled", 0., 2., 10., 35.}, Case{"scaled, other way round", 0., 2., 35., 10.}, Case{"turned and scaled", 2.5, 0.4, 35., 10.}}) {
        Model        model;
        ModelObject *object = add_object(model);
        object->config.set("extruder", 1);
        add_painted_cube(*object)->config.set("extruder", 3);
        add_painted_cube(*object, Vec3d(25., 0., 0.))->config.set("extruder", 4);
        object->instances.front()->set_rotation(Vec3d(0., 0., c.turned));
        object->instances.front()->set_scaling_factor(Vec3d(c.scale, c.scale, c.scale));
        object->instances.front()->set_offset(Vec3d(135., 135., 0.));
        const Transform3d instance = object->instances.front()->get_transformation().get_matrix_no_offset();
        for (bool plug : {true, false}) {
            ModelVolume *connector = object->add_volume(make_cylinder(2. * c.scale, 6. * c.scale, PI / 20.), false);
            connector->set_type(ModelVolumeType::NEGATIVE_VOLUME);
            connector->cut_info = ModelVolume::CutInfo(plug ? CutConnectorType::Plug : CutConnectorType::Dowel, 0.1f, 0.1f);
            // GLGizmoCut3D::unproject_on_cut_plane() only takes the offset of the instance away: turned and scaled already
            connector->set_offset(instance * Vec3d(plug ? c.plug : c.dowel, 10., 7.));
        }
        Cut cut(object, 0, Geometry::translation_transform(Vec3d(0., 0., 10. * c.scale)), BOTH | ModelObjectCutAttribute::KeepPaint | ModelObjectCutAttribute::CreateDowels);
        const ModelObjectPtrs &objects = cut.perform_with_plane();
        REQUIRE(objects.size() == 3);
        int plugs = 0;
        for (const ModelVolume *volume : objects[1]->volumes)
            if (volume->is_model_part() && volume->is_cut_connector()) {
                ++plugs;
                std::printf("      %s: plug %d, dowel %d\n", c.name, volume->extruder_id(), objects[2]->volumes.front()->extruder_id());
                CHECK(volume->extruder_id() == (c.plug < 20. ? 3 : 4));
                CHECK_FALSE(has_paint(*volume));
            }
        CHECK(plugs == 1);
        CHECK(objects[2]->volumes.front()->extruder_id() == (c.dowel < 20. ? 3 : 4));
        CHECK(nothing_painted({objects[2]}));
    }
}

// cut_mesh() leaves out what lies in the plane of the cut, the cap takes its place
TEST_CASE("Cut keeps paint: faces in the plane of the cut", "[PaintTransfer][Cut]")
{
    // a step: 20 x 20 mm, 10 mm high, half of it 20 mm
    indexed_triangle_set step;
    for (float y : {0.f, 20.f})
        for (const Vec2f &p : {Vec2f(0.f, 0.f), Vec2f(20.f, 0.f), Vec2f(20.f, 10.f), Vec2f(10.f, 10.f), Vec2f(10.f, 20.f), Vec2f(0.f, 20.f)})
            step.vertices.emplace_back(p.x(), y, p.y());
    for (int i : {4, 5, 0, 1}) {
        const int next = (i + 1) % 6;
        step.indices.emplace_back(3, i, next);
        step.indices.emplace_back(9, next + 6, i + 6);
    }
    for (int i = 0; i < 6; ++i) {
        const int next = (i + 1) % 6;
        step.indices.emplace_back(i, i + 6, next + 6);
        step.indices.emplace_back(i, next + 6, next);
    }
    REQUIRE(its_num_open_edges(step) == 0);
    REQUIRE(its_volume(step) > 5900.f);

    for (const auto &[name, height, mirror] : {std::tuple{"on the top", 20., 1.}, std::tuple{"on the bottom", 0., 1.}, std::tuple{"on the step", 10., 1.}, std::tuple{"on the step, mirrored", 10., -1.}}) {
        Model        model;
        ModelObject *object = add_object(model);
        ModelVolume *volume = object->add_volume(TriangleMesh(step), false);
        PaintSet     paint;
        for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
            paint[kind] = paint_bands(volume->mesh(), TILTED, kind == COLORS ? BANDS : std::vector<Band>{{9., 1}, {14., 2}, {1e9, 0}});
        set_paint(*volume, std::move(paint));
        volume->set_mirror(Vec3d(mirror, 1., 1.));
        Cut cut(object, 0, Geometry::translation_transform(Vec3d(10., 10., height)), BOTH | ModelObjectCutAttribute::KeepPaint);
        const ModelObjectPtrs &kept = cut.perform_with_plane();
        for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
            CHECK(same_areas(name, areas_of(model.objects, kind), areas_of(kept, kind), 0.01, 0.02));
        for (const ModelObject *part : kept)
            for (const ModelVolume *v : part->volumes)
                for (const Data *data : all_kinds(*v))
                    CHECK(reads_back(v->mesh(), *data));
    }
}

TEST_CASE("Simplify keeps paint", "[PaintTransfer]")
{
    // a ball with waves, simplified to a tenth and to a hundredth of its triangles
    indexed_triangle_set ball = its_make_sphere(20., PI / 180.);
    for (stl_vertex &v : ball.vertices)
        v *= 1.f + 0.01f * std::sin(v.x()) * std::sin(v.y());
    const TriangleMesh mesh(ball);
    const std::vector<Band> bands{{-8., 1}, {-2., 0}, {3., 20}, {9., 3}, {1e9, 0}};
    for (int divisor : {10, 100}) {
        Model        model;
        ModelObject *object = add_object(model);
        ModelVolume *volume = object->add_volume(mesh, false);
        PaintSet     paint;
        paint[1]      = paint_bands(mesh, Vec3d::UnitX(), {{-5., 0}, {5., 2}, {1e9, 0}});
        paint[COLORS] = paint_bands(mesh, TILTED, bands);
        paint[3]      = paint_bands(mesh, TILTED, {{0., 1}, {1e9, 2}}); // all over
        set_paint(*volume, std::move(paint));
        const PaintSource source(*volume);
        const Areas       before[2] = {areas_of({object}, 1), areas_of({object}, COLORS)};

        indexed_triangle_set its = ball;
        float                max_error = std::numeric_limits<float>::max();
        its_quadric_edge_collapse(its, uint32_t(ball.indices.size() / divisor), &max_error);
        volume->set_mesh(std::move(its));
        const double found = carry_paint_to_simplified(source, *volume);
        std::printf("      %zu to %zu triangles: %.4f of the painted area\n", ball.indices.size(), volume->mesh().its.indices.size(), found);
        CHECK(found > 0.98);
        CHECK(same_areas("seam", before[0], areas_of({object}, 1), 0.03));
        CHECK(same_areas("colors", before[1], areas_of({object}, COLORS), 0.03, 0.03));
        for (const Data *data : all_kinds(*volume))
            CHECK(reads_back(volume->mesh(), *data));
        CHECK(volume->supported_facets.empty());
        CHECK(volume->fuzzy_skin_facets.get_data().triangles_to_split.size() == volume->mesh().its.indices.size());
        CHECK_FALSE(volume->fuzzy_skin_facets.get_data().used_states[0]);

        // the paint is where it was
        const auto painted = facets(volume->mesh(), volume->mmu_segmentation_facets.get_data());
        int        wrong = 0, all = 0;
        for (const auto &[state, part] : painted)
            for (const auto &f : part.indices) {
                const double position = TILTED.dot(((part.vertices[f[0]] + part.vertices[f[1]] + part.vertices[f[2]]) / 3.f).cast<double>());
                ++all;
                wrong += state_at(bands, position - 0.3) != state && state_at(bands, position + 0.3) != state;
            }
        CHECK(all > 100);
        CHECK(wrong < all / 100);
    }
}

TEST_CASE("Split keeps paint", "[PaintTransfer]")
{
    // two cubes in one mesh, the second one inside out: it is turned round by the split
    TriangleMesh both = make_cube(20., 20., 20.), other = make_cube(10., 10., 10.);
    other.translate(30.f, 0.f, 0.f);
    other.flip_triangles();
    both.merge(other);
    auto fill = [&both](Model &model) {
        ModelObject *object = add_object(model);
        ModelVolume *volume = object->add_volume(both, false);
        PaintSet     paint;
        paint[0]      = paint_bands(both, Vec3d::UnitZ(), {{3., 1}, {1e9, 0}});
        paint[1]      = paint_bands(both, Vec3d::UnitY(), {{3., 0}, {5., 2}, {1e9, 0}});
        paint[COLORS] = paint_bands(both);
        paint[3]      = paint_bands(both, Vec3d::UnitZ(), {{5., 0}, {1e9, 1}});
        set_paint(*volume, std::move(paint));
        return object;
    };
    for (bool keep : {true, false}) {
        Model        model;
        ModelObject *object = fill(model);
        std::array<Areas, PAINT_KINDS> before;
        for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
            before[kind] = areas_of({object}, kind);

        // to objects
        ModelObjectPtrs objects;
        object->split(&objects, keep);
        REQUIRE(objects.size() == 2);
        if (keep)
            for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
                CHECK(same_areas("to objects", before[kind], areas_of(objects, kind), 0.01));
        else
            CHECK(nothing_painted(objects));

        // to parts
        REQUIRE(object->volumes.front()->split(1, keep) == 2);
        REQUIRE(object->volumes.size() == 2);
        if (keep)
            for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
                CHECK(same_areas("to parts", before[kind], areas_of({object}, kind), 0.01));
        else
            CHECK(nothing_painted({object}));
        for (const ModelVolume *volume : object->volumes)
            for (const Data *data : all_kinds(*volume))
                CHECK(reads_back(volume->mesh(), *data));

        // the parts to objects again: whole parts, all four kinds or the colours only as before
        objects.clear();
        object->split(&objects, keep);
        REQUIRE(objects.size() == 2);
        if (keep)
            for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
                CHECK(same_areas("parts to objects", before[kind], areas_of(objects, kind), 0.01));
    }
}

TEST_CASE("Subdivision keeps paint", "[PaintTransfer]")
{
    TriangleMesh cube = make_cube(20., 20., 20.);
    // a repeated triangle is dropped before the subdivision, the numbers behind it must still fit
    cube.its.indices.insert(cube.its.indices.begin() + 5, cube.its.indices[2]);
    cube = TriangleMesh(cube.its);
    const Data      data = paint_bands(make_cube(20., 20., 20.));
    Data            shifted = data; // the paint for the mesh with the repeated triangle, which is not painted
    for (auto &face : shifted.triangles_to_split)
        if (face.triangle_idx >= 5)
            ++face.triangle_idx;

    bool               ok = false;
    FlatSubdivision    flat;
    const TriangleMesh smooth = TriangleMeshDeal::smooth_triangle_mesh(cube, ok, &flat);
    REQUIRE(ok);
    REQUIRE(smooth.its.indices.size() == 48);
    REQUIRE(flat.its.indices == smooth.its.indices);
    REQUIRE(flat.parents.size() == 48);
    CHECK(distance_from_parents(cube.its, flat.its, flat.parents) < 1e-5);
    CHECK(std::abs(area(flat.its) - 2400.) < 1e-2);
    const Data on_flat = transfer_paint(PaintSource(cube.its, only_colors(shifted)), flat.its, &flat.parents)[COLORS];
    CHECK(same_areas("flat", areas(make_cube(20., 20., 20.), data), areas(TriangleMesh(flat.its), on_flat), 0.01));
    CHECK(reads_back(smooth, on_flat));
    // the same mesh as without the additional output
    CHECK(TriangleMeshDeal::smooth_triangle_mesh(cube, ok).its.vertices == smooth.its.vertices);
}

TEST_CASE("Another file for a part keeps paint", "[PaintTransfer]")
{
    // the same cube with other triangles
    bool            ok = false;
    FlatSubdivision flat;
    TriangleMeshDeal::smooth_triangle_mesh(make_cube(20., 20., 20.), ok, &flat);
    REQUIRE(ok);
    const TriangleMesh finer(flat.its);

    struct Case
    {
        const char *name;
        Vec3d       offset;   // of the new part against the old one
        Vec3f       exported; // position of the mesh in the new file
        double      scale;
        double      found;
    };
    for (const Case &c : {Case{"same place", Vec3d::Zero(), Vec3f::Zero(), 1., 1.}, Case{"corrected by the matrix", Vec3d(-7., 2., 1.), Vec3f(7.f, -2.f, -1.f), 1., 1.},
                          Case{"exported at another place", Vec3d::Zero(), Vec3f(12.f, 0.f, 3.f), 1., 1.}, Case{"offset lost, as after inches", Vec3d(40., 0., 0.), Vec3f::Zero(), 1., 1.},
                          Case{"another model", Vec3d::Zero(), Vec3f::Zero(), 0.5, 0.}}) {
        Model        model;
        ModelObject *object = add_object(model);
        ModelVolume *old_part = add_painted_cube(*object, Vec3d(5., 6., 7.));
        old_part->set_rotation(Vec3d(0.3, 0.2, 0.1));
        object->instances.front()->set_scaling_factor(Vec3d(2., 2., 2.));
        TriangleMesh mesh = finer;
        mesh.scale(float(c.scale));
        mesh.translate(c.exported);
        ModelVolume *new_part = object->add_volume(mesh, false);
        new_part->set_transformation(old_part->get_transformation());
        new_part->set_offset(old_part->get_offset() + old_part->get_transformation().get_matrix_no_offset() * c.offset);
        const double found = carry_paint_over(*old_part, *new_part);
        std::printf("      %s: %.4f of the painted area\n", c.name, found);
        if (c.found == 1.) {
            CHECK(found >= 0.98);
            for (size_t kind = 0; kind < PAINT_KINDS; ++kind)
                CHECK(same_areas(c.name, areas(old_part->mesh(), *all_kinds(*old_part)[kind]), areas(new_part->mesh(), *all_kinds(*new_part)[kind]), 0.02));
        } else
            CHECK(found < 0.5);
        for (const Data *data : all_kinds(*new_part))
            CHECK(reads_back(new_part->mesh(), *data));
    }

    // paint that comes with the new file stays
    Model        model;
    ModelObject *object   = add_object(model);
    ModelVolume *old_part = add_painted_cube(*object);
    ModelVolume *new_part = object->add_volume(finer, false);
    const Data   own      = paint_bands(finer, Vec3d::UnitX(), {{5., 11}, {1e9, 0}});
    new_part->mmu_segmentation_facets.set_data(Data(own));
    CHECK(carry_paint_over(*old_part, *new_part) >= 0.98);
    CHECK(new_part->mmu_segmentation_facets.get_data() == own);
    CHECK_FALSE(new_part->seam_facets.empty());

    // nothing painted, nothing to say
    ModelVolume *plain = object->add_volume(make_cube(20., 20., 20.), false);
    CHECK(carry_paint_over(*plain, *new_part) == 1.);
}

// The model got taller or shorter from the same origin: what is painted stays at its height.
TEST_CASE("Another file for a part keeps paint: other height", "[PaintTransfer]")
{
    for (double height : {30., 10.}) {
        Model        model;
        ModelObject *object   = add_object(model);
        ModelVolume *old_part = object->add_volume(make_cube(20., 20., 20.), false);
        set_paint(*old_part, only_colors(paint_bands(old_part->mesh(), Vec3d::UnitZ(), {{12., 0}, {18., 3}, {1e9, 0}})));
        old_part->center_geometry_after_creation();
        ModelVolume *new_part = object->add_volume(make_cube(20., 20., height), false);
        new_part->center_geometry_after_creation();
        const double found = carry_paint_over(*old_part, *new_part);
        auto         painted = facets(new_part->mesh(), new_part->mmu_segmentation_facets.get_data());
        std::printf("      height 20 -> %.0f: %.4f of the painted area\n", height, found);
        if (height > 20.) {
            CHECK(found >= 0.98);
            REQUIRE(painted.count(3) == 1);
            its_transform(painted[3], new_part->get_matrix());
            const BoundingBoxf3 box = TriangleMesh(painted[3]).bounding_box();
            CHECK(std::abs(box.min.z() - 12.) < 0.05);
            CHECK(std::abs(box.max.z() - 18.) < 0.05);
        } else {
            CHECK(found < 0.01);
            CHECK(painted.empty());
        }
    }
}

namespace {

// every point back to the closest one on `old`
TriangleMesh pressed_flat(const indexed_triangle_set &old, indexed_triangle_set relief)
{
    const auto tree = AABBTreeIndirect::build_aabb_tree_over_indexed_triangle_set(old.vertices, old.indices);
    for (stl_vertex &v : relief.vertices) {
        size_t face = 0;
        Vec3f  point;
        AABBTreeIndirect::squared_distance_to_indexed_triangle_set(old.vertices, old.indices, tree, v, face, point);
        v = point;
    }
    return TriangleMesh(relief);
}

} // namespace

// A texture moves the surface by more than the distance at which paint is looked for elsewhere, and some walls of the relief
// stand upright. The paint has to stay on the place of the old surface it was on.
TEST_CASE("Paint stays in place under a relief", "[PaintTransfer][Texture]")
{
    const indexed_triangle_set cube = its_make_cube(20., 20., 20.);
    PaintSet                   paint;
    paint[1]                       = paint_bands(TriangleMesh(cube), Vec3d::UnitX(), {{8., 0}, {12., 2}, {1e9, 0}});
    paint[COLORS]                  = paint_bands(TriangleMesh(cube), TILTED, {{8., 3}, {14., 0}, {20., 40}, {1e9, 0}});
    paint[FIRST_TEXTURE_PAINT + 5] = paint_bands(TriangleMesh(cube), Vec3d::UnitZ(), {{10., 1}, {1e9, 0}});
    const PaintSource source(cube, paint);

    for (bool only_top : {false, true}) {
        indexed_triangle_set relief = subdivide_mesh_uniform(cube, 0.f, 5);
        for (stl_vertex &v : relief.vertices) {
            Vec3f direction = Vec3f::Zero();
            for (int k = 0; k < 3; ++k)
                if (v[k] < 1e-4f || v[k] > 20.f - 1e-4f)
                    direction[k] = v[k] < 1e-4f ? -1.f : 1.f;
            if (only_top && (v.z() < 20.f - 1e-4f || v.x() < 1.f || v.x() > 19.f || v.y() < 1.f || v.y() > 19.f))
                continue;
            v += direction * (std::sin(v.x()) * std::sin(v.y() + 0.5f) * std::sin(v.z() + 0.5f) > 0.f ? 1.5f : 0.f);
        }
        PaintTransferStats stats;
        const PaintSet     found = transfer_paint_to_relief(source, relief, {}, &stats);
        const TriangleMesh flat  = pressed_flat(cube, relief);
        for (size_t kind : {size_t(1), COLORS, FIRST_TEXTURE_PAINT + 5}) {
            CHECK(same_areas(only_top ? "relief on top" : "relief all over", areas(TriangleMesh(cube), paint[kind]), areas(flat, found[kind]), 0.02));
            CHECK(reads_back(TriangleMesh(relief), found[kind]));
        }
        CHECK(found[0].triangles_to_split.empty());
        CHECK(found[3].triangles_to_split.empty());
    }

    // without a relief it is an ordinary transfer
    const PaintSet same = transfer_paint_to_relief(source, cube);
    CHECK(same_areas("no relief", areas(TriangleMesh(cube), paint[COLORS]), areas(TriangleMesh(cube), same[COLORS]), 1e-3));
    CHECK(transfer_paint_to_relief(PaintSource(cube, PaintSet()), cube)[COLORS].triangles_to_split.empty());
}

// Both halves of a cut and the pieces of a split need the pictures too, else the areas have nothing to show.
TEST_CASE("Cut and split keep texture layers", "[PaintTransfer][Texture][Cut]")
{
    Model        model;
    ModelObject *object = add_object(model);
    add_painted_cube(*object);
    Cut cut_tool(object, 0, tilted_cut(), BOTH | ModelObjectCutAttribute::KeepPaint);
    for (const ModelObject *half : cut_tool.perform_with_plane())
        for (const ModelVolume *volume : half->volumes) {
            REQUIRE(volume->texture_displacement_layers.size() == 1);
            CHECK(volume->texture_displacement_layers.front().slot == 2);
            CHECK_FALSE(volume->texture_displacement_facet(2).empty());
        }

    TriangleMesh two = make_cube(10., 10., 10.), other = make_cube(10., 10., 10.);
    other.translate(20.f, 0.f, 0.f);
    two.merge(other);
    ModelObject *pair   = add_object(model);
    ModelVolume *volume = pair->add_volume(two, false);
    PaintSet     paint;
    paint[FIRST_TEXTURE_PAINT + 2] = paint_bands(two, Vec3d::UnitZ(), {{5., 1}, {1e9, 0}});
    set_paint(*volume, std::move(paint));
    volume->texture_displacement_layers.resize(1);
    volume->texture_displacement_layers.front().slot = 2;
    REQUIRE(volume->split(1, true) == 2);
    for (const ModelVolume *part : pair->volumes) {
        CHECK(part->texture_displacement_layers.size() == 1);
        CHECK_FALSE(part->texture_displacement_facet(2).empty());
    }
}
