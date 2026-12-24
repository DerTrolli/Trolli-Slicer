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

TEST_CASE("Gradient course: circle and repeat of a row, and an older circle that is not pure", "[MixedGradient]")
{
    MixedFilament row;
    row.component_a       = 1;
    row.component_b       = 2;
    row.gradient_enabled  = true;
    row.gradient_circular = true;
    MixedGradient::GradientCourse course = gradient_course(row, 4);
    REQUIRE(course.circular);
    REQUIRE(!course.repeating);
    REQUIRE(course.segments() == 2);
    // 80 % to 20 % would jump where the circle closes
    REQUIRE(course.share_first == 0.);
    REQUIRE(course.share_last == 1.);
    course.set_range(5., 45.);
    REQUIRE(near(course.s_at(0., 0., 25.), 1.));
    REQUIRE(near(course.s_at(0., 0., 45.), 2.));
    REQUIRE(gradient_display_ids(row, 4) == std::vector<unsigned int>{1, 2, 1});

    row.gradient_repeat_mm = 20.f;
    course = gradient_course(row, 4);
    REQUIRE(course.repeating);
    course.set_range(5., 45.); // only its start counts
    REQUIRE(near(course.length_mm, 20.));
    REQUIRE(near(course.s_at(0., 0., 5.), 0.));
    REQUIRE(near(course.s_at(0., 0., 25.), 2.));
    REQUIRE(near(course.shortest_smooth_length(0.2), 0.4 / 0.12));

    // the height is kept but not used while the gradient is not circular
    row.gradient_circular = false;
    course = gradient_course(row, 4);
    REQUIRE(!course.repeating);
    REQUIRE(course.segments() == 1);
    REQUIRE(gradient_display_ids(row, 4) == std::vector<unsigned int>{1, 2});
}

TEST_CASE("Gradient rows: circle and repeat are saved, other rows are saved as before", "[MixedGradient]")
{
    const std::vector<std::string> colours{"#0000FF", "#FF0000", "#00FF00", "#FFFF00"};
    MixedFilamentManager           manager;
    manager.add_custom_filament(1, 2, 50, colours);
    MixedFilament edited      = manager.mixed_filaments().back();
    edited.gradient_enabled   = true;
    edited.ui_mode            = 3;
    edited.gradient_start     = MixedFilament::k_pure_gradient_dominant;
    edited.gradient_end       = MixedFilament::k_pure_gradient_minority;
    const uint64_t stable_id  = manager.mixed_filaments().back().stable_id;
    manager.mixed_filaments().back().take_settings_from(edited);
    REQUIRE(manager.mixed_filaments().back() == edited);
    REQUIRE(manager.serialize_custom_entries().find(",q") == std::string::npos);

    edited.gradient_circular      = true;
    edited.gradient_repeat_mm     = 12.5f;
    edited.gradient_component_ids = "123";
    REQUIRE(manager.mixed_filaments().back() != edited);
    manager.mixed_filaments().back().take_settings_from(edited);
    const std::string text = manager.serialize_custom_entries();
    REQUIRE(text.find(",q1/12.5") != std::string::npos);

    MixedFilamentManager read;
    read.load_custom_entries(text, colours);
    REQUIRE(read.mixed_filaments().back() == manager.mixed_filaments().back());
    REQUIRE(read.mixed_filaments().back().stable_id == stable_id);
    REQUIRE(read.serialize_custom_entries() == text);

    // A version without the token (0.3.0 and before) takes it for a layer pattern and must find that it is none.
    REQUIRE(MixedFilamentManager::normalize_manual_pattern("q1/12.5").empty());
    REQUIRE(MixedFilamentManager::normalize_manual_pattern("q1/12.5/1").empty());

    // damaged or foreign values
    const auto parsed = [&](const std::string &token) {
        std::string row = text;
        const size_t at = row.find(",q1/"), end = row.find(',', at + 1);
        row.replace(at, end == std::string::npos ? std::string::npos : end - at, "," + token);
        MixedFilamentManager other;
        other.load_custom_entries(row, colours);
        return other.mixed_filaments().back();
    };
    REQUIRE(!parsed("q").gradient_circular);
    REQUIRE(parsed("q1").gradient_circular);
    REQUIRE(parsed("q1").gradient_repeat_mm == 0.f);
    REQUIRE(parsed("q1/-5").gradient_repeat_mm == 0.f);
    REQUIRE(parsed("q1/nan").gradient_repeat_mm == 0.f);
    REQUIRE(parsed("q1/0.01").gradient_repeat_mm == MixedFilament::k_min_gradient_repeat_mm);
    REQUIRE(parsed("q1/20/1/7").gradient_repeat_mm == 20.f); // more fields of a later version
    REQUIRE(parsed("q1/20/1/7").manual_pattern.empty());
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
