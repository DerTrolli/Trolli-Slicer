#include <catch2/catch_test_macros.hpp>

#include "libslic3r/GradientField.hpp"
#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleSelector.hpp"

#include <cmath>

using namespace Slic3r;

namespace {

bool near(double a, double b) { return std::abs(a - b) < 1e-4; }

// a 20 x 20 x 20 mm cube from 0 to 20 in a part that prints in `filament`
ModelVolume *add_cube(ModelObject &object, int filament)
{
    ModelVolume *volume = object.add_volume(make_cube(20., 20., 20.), false);
    volume->config.set("extruder", filament);
    return volume;
}

} // namespace

TEST_CASE("Gradient course: end shares of rows stored in either direction", "[MixedGradient]")
{
    MixedFilament row;
    row.component_a      = 1;
    row.component_b      = 2;
    row.gradient_enabled = true;

    // component_a from 30 % at the bottom to 90 % at the top
    row.gradient_start = 0.3f;
    row.gradient_end   = 0.9f;
    MixedGradient::GradientCourse course = gradient_course(row, 4);
    REQUIRE(course.stops == std::vector<unsigned int>{2, 1});
    REQUIRE(near(course.share_first, 0.3));
    REQUIRE(near(course.share_last, 0.9));

    row.gradient_start = 0.9f;
    row.gradient_end   = 0.3f;
    course = gradient_course(row, 4);
    REQUIRE(course.stops == std::vector<unsigned int>{1, 2});
    REQUIRE(near(course.share_first, 0.1));
    REQUIRE(near(course.share_last, 0.7));

    // new mixes are pure at both ends
    row.gradient_start = MixedFilament::k_pure_gradient_minority;
    row.gradient_end   = MixedFilament::k_pure_gradient_dominant;
    course = gradient_course(row, 4);
    REQUIRE(course.share_first == 0.);
    REQUIRE(course.share_last == 1.);
}

TEST_CASE("Gradient range: assigned, painted and turned parts", "[MixedGradient]")
{
    Model        model;
    ModelObject *object = model.add_object();
    ModelVolume *volume = add_cube(*object, 5);

    auto range = gradient_extent(*object, Transform3d::Identity(), 5, Vec3d::UnitZ());
    REQUIRE(range.has_value());
    REQUIRE(near(range->first, 0.));
    REQUIRE(near(range->second, 20.));
    REQUIRE(!gradient_extent(*object, Transform3d::Identity(), 6, Vec3d::UnitZ()).has_value());

    // standing on an edge
    const Transform3d turned(Eigen::AngleAxisd(0.25 * PI, Vec3d::UnitX()));
    range = gradient_extent(*object, turned, 5, Vec3d::UnitZ());
    REQUIRE(range.has_value());
    REQUIRE(near(range->second - range->first, 20. * std::sqrt(2.)));

    // paint the top face with filament 6: the rest of the part still reaches from 0 to 20, the paint is only at 20
    TriangleSelector selector(volume->mesh());
    const indexed_triangle_set &its = volume->mesh().its;
    for (size_t i = 0; i < its.indices.size(); ++i)
        if (its.vertices[its.indices[i][0]].z() > 19.f && its.vertices[its.indices[i][1]].z() > 19.f && its.vertices[its.indices[i][2]].z() > 19.f)
            selector.set_facet(int(i), EnforcerBlockerType(6));
    volume->mmu_segmentation_facets.set(selector);
    range = gradient_extent(*object, Transform3d::Identity(), 6, Vec3d::UnitZ());
    REQUIRE(range.has_value());
    REQUIRE(near(range->first, 20.));
    REQUIRE(near(range->second, 20.));
    range = gradient_extent(*object, Transform3d::Identity(), 5, Vec3d::UnitZ());
    REQUIRE(range.has_value());
    REQUIRE(near(range->first, 0.));

    // a second part in the same filament lengthens the gradient
    add_cube(*object, 6)->set_offset(Vec3d(0., 0., 30.));
    range = gradient_extent(*object, Transform3d::Identity(), 6, Vec3d::UnitZ());
    REQUIRE(range.has_value());
    REQUIRE(near(range->first, 20.));
    REQUIRE(near(range->second, 50.));
}
