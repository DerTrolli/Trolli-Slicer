#include <catch2/catch_test_macros.hpp>

#include "libslic3r/GradientField.hpp"
#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/MixedGradient.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleSelector.hpp"

#include <algorithm>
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
    REQUIRE(parsed("q1/20/1/7").gradient_bottom_up);
    REQUIRE(!parsed("q1/20").gradient_bottom_up);

    // always from the bottom up, without a circle
    MixedFilament upright = edited;
    upright.gradient_circular  = false;
    upright.gradient_repeat_mm = 0.f;
    upright.gradient_bottom_up = true;
    manager.mixed_filaments().back().take_settings_from(upright);
    const std::string upright_text = manager.serialize_custom_entries();
    REQUIRE(upright_text.find(",q0/0") != std::string::npos);
    MixedFilamentManager read_upright;
    read_upright.load_custom_entries(upright_text, colours);
    REQUIRE(read_upright.mixed_filaments().back().gradient_bottom_up);
    REQUIRE(read_upright.mixed_filaments().back() == manager.mixed_filaments().back());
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

TEST_CASE("Gradient lock: painted and assigned parts turn with the model", "[MixedGradient]")
{
    const auto all_gradients = [](unsigned int) { return GradientLock::Lock; };
    const auto is_z = [](const std::optional<Vec3d> &d, const Vec3d &wanted) { return d.has_value() && (*d - wanted).norm() < 1e-4; };

    Model        model;
    ModelObject *object = model.add_object();
    ModelVolume *volume = add_cube(*object, 5);
    object->add_instance();
    REQUIRE(!gradient_direction(*object, Transform3d::Identity(), 5).has_value());

    // assigned, without any paint
    REQUIRE(lock_gradients(*object, all_gradients, true));
    REQUIRE(!lock_gradients(*object, all_gradients, true)); // nothing changes the second time
    REQUIRE(is_z(gradient_direction(*object, object->instances.front()->get_matrix(), 5), Vec3d::UnitZ()));

    // lying on its side; the lock stays where it was on the model, also after another run
    object->instances.front()->set_rotation(Vec3d(0.5 * PI, 0., 0.));
    REQUIRE(!lock_gradients(*object, all_gradients, true));
    REQUIRE(is_z(gradient_direction(*object, object->instances.front()->get_matrix(), 5), Vec3d(0., -1., 0.)));
    // scaled: the direction stays perpendicular to the planes of one colour
    object->instances.front()->set_scaling_factor(Vec3d(1., 1., 3.));
    REQUIRE(is_z(gradient_direction(*object, object->instances.front()->get_matrix(), 5), Vec3d(0., -1., 0.)));
    object->instances.front()->set_scaling_factor(Vec3d::Ones());

    // not a gradient for a while, then one again
    REQUIRE(!lock_gradients(*object, [](unsigned int) { return GradientLock::Keep; }, true));
    REQUIRE(is_z(gradient_direction(*object, object->instances.front()->get_matrix(), 5), Vec3d(0., -1., 0.)));

    // paint removed or mesh replaced: the assigned filament keeps its direction
    volume->mmu_segmentation_facets.reset();
    REQUIRE(is_z(gradient_direction(*object, object->instances.front()->get_matrix(), 5), Vec3d(0., -1., 0.)));

    // a part added later follows the first one, however it is turned itself
    ModelVolume *second = add_cube(*object, 5);
    second->set_rotation(Vec3d(0., 0.25 * PI, 0.));
    REQUIRE(lock_gradients(*object, all_gradients, true));
    const auto anchors = MixedGradient::parse_anchors(second->mmu_segmentation_facets.gradient_anchors());
    REQUIRE(anchors.count(5) == 1);
    const Vec3d in_object = second->get_matrix().linear() * Vec3d(anchors.at(5)[0], anchors.at(5)[1], anchors.at(5)[2]);
    REQUIRE((in_object - Vec3d::UnitZ()).norm() < 1e-4);

    // the numbers of the filaments move
    EnforcerBlockerStateMap state_map;
    for (size_t i = 0; i < state_map.size(); ++i)
        state_map[i] = EnforcerBlockerType(i);
    state_map[5] = EnforcerBlockerType(6);
    volume->config.set("extruder", 6);
    volume->remap_extruder_ids(8, state_map);
    REQUIRE(is_z(gradient_direction(*object, object->instances.front()->get_matrix(), 6), Vec3d(0., -1., 0.)));

    // another filament: the old lock is kept until the numbers are settled, then dropped
    volume->config.set("extruder", 1);
    lock_gradients(*object, [](unsigned int id) { return id > 4 ? GradientLock::Lock : GradientLock::Keep; }, false);
    REQUIRE(MixedGradient::parse_anchors(volume->mmu_segmentation_facets.gradient_anchors()).count(6) == 1);
    lock_gradients(*object, [](unsigned int id) { return id > 4 ? GradientLock::Lock : GradientLock::Keep; }, true);
    REQUIRE(volume->mmu_segmentation_facets.gradient_anchors().empty());

    // always from the bed up: no lock; switched off again it takes the direction of that moment
    REQUIRE(lock_gradients(*object, [](unsigned int id) { return id == 5 ? GradientLock::Release : GradientLock::Keep; }, true));
    REQUIRE(!gradient_direction(*object, Transform3d::Identity(), 5).has_value());
    REQUIRE(lock_gradients(*object, all_gradients, true));
    REQUIRE(is_z(gradient_direction(*object, object->instances.front()->get_matrix(), 5), Vec3d::UnitZ()));
}

TEST_CASE("Gradient lock: pieces of a cut or split part keep it", "[MixedGradient]")
{
    Model        model;
    ModelObject *object = model.add_object();
    indexed_triangle_set two = its_make_cube(10., 10., 10.);
    indexed_triangle_set far = its_make_cube(10., 10., 10.);
    its_translate(far, Vec3f(30.f, 0.f, 0.f));
    its_merge(two, far);
    ModelVolume *volume = object->add_volume(TriangleMesh(std::move(two)), false);
    volume->config.set("extruder", 5);
    object->add_instance();
    volume->mmu_segmentation_facets.set_gradient_anchors("5:1,0,0");
    REQUIRE(volume->split(4) == 2);
    REQUIRE(object->volumes.size() == 2);
    for (const ModelVolume *part : object->volumes)
        REQUIRE(part->mmu_segmentation_facets.gradient_anchors() == "5:1,0,0");

    // a mesh turned by 90 degrees about y: x of the old one is -z of the new one
    const Matrix3d turned = Eigen::AngleAxisd(0.5 * PI, Vec3d::UnitY()).toRotationMatrix();
    const auto     moved  = MixedGradient::parse_anchors(transformed_gradient_anchors("5:1,0,0", turned));
    REQUIRE(near(moved.at(5)[0], 0.));
    REQUIRE(near(moved.at(5)[2], -1.));
}

namespace {

// Paints the facets of a mesh that `where` accepts by their centre.
template<typename Where> void paint(ModelVolume &volume, int filament, const Where &where)
{
    TriangleSelector            selector(volume.mesh());
    const indexed_triangle_set &its = volume.mesh().its;
    for (size_t i = 0; i < its.indices.size(); ++i) {
        const auto &f      = its.indices[i];
        const Vec3f centre = (its.vertices[f(0)] + its.vertices[f(1)] + its.vertices[f(2)]) / 3.f;
        if (where(centre))
            selector.set_facet(int(i), EnforcerBlockerType(filament));
    }
    volume.mmu_segmentation_facets.set(selector);
}

// A cylinder standing on the bed: vertical strips of two facets, 100 of them
TriangleMesh tall_cylinder() { return make_cylinder(20., 40., 2. * PI / 100.); }

} // namespace

TEST_CASE("Gradient lines: separate patches of paint run by themselves, touching ones are one", "[MixedGradient]")
{
    Model        model;
    ModelObject &object = *model.add_object();

    // three cubes in one part, of different height and apart from each other
    TriangleMesh mesh = make_cube(5., 5., 40.);
    TriangleMesh middle = make_cube(5., 5., 10.), low = make_cube(5., 5., 0.4);
    middle.translate(20.f, 0.f, 10.f);
    low.translate(27.f, 0.f, 10.f);
    mesh.merge(middle);
    mesh.merge(low);
    ModelVolume *volume = object.add_volume(mesh, false);
    volume->config.set("extruder", 1);
    paint(*volume, 6, [](const Vec3f &) { return true; });

    std::vector<GradientPieces> parts{gradient_pieces(*volume, 6)};
    std::vector<Transform3d>    trafos{Transform3d::Identity()};
    REQUIRE(!parts.front().assigned);
    REQUIRE(parts.front().pieces.size() == 3);
    std::vector<GradientLine> lines = gradient_lines(parts, trafos, Vec3d::UnitZ());
    REQUIRE(lines.size() == 2);
    REQUIRE((near(lines[0].lo, 0.) && near(lines[0].hi, 40.)));
    REQUIRE((near(lines[1].lo, 10.) && near(lines[1].hi, 20.)));
    REQUIRE(lines[0].pieces.size() == 1);
    REQUIRE(lines[1].pieces.size() == 2); // the speck belongs to the cube beside it and does not change its range

    // the other way round, and placed somewhere else
    trafos.front().translate(Vec3d(100., 50., 5.));
    lines = gradient_lines(parts, trafos, -Vec3d::UnitZ());
    REQUIRE((near(lines[0].lo, -45.) && near(lines[0].hi, -5.)));

    // assigned instead of painted: all of it is one line, together with other parts
    volume->config.set("extruder", 6);
    ModelVolume *second = add_cube(object, 6);
    parts  = {gradient_pieces(*volume, 6), gradient_pieces(*second, 6)};
    trafos = {Transform3d::Identity(), Transform3d(Eigen::Translation3d(0., 0., 40.))};
    REQUIRE(parts.front().assigned);
    lines = gradient_lines(parts, trafos, Vec3d::UnitZ());
    REQUIRE(lines.size() == 1);
    REQUIRE((near(lines[0].lo, 0.) && near(lines[0].hi, 60.)));

    REQUIRE(gradient_pieces(*volume, 7).pieces.empty());
    REQUIRE(gradient_lines({gradient_pieces(*volume, 7)}, {Transform3d::Identity()}, Vec3d::UnitZ()).empty());
}

TEST_CASE("Gradient lines: patches that touch at an edge or a corner are connected, also when they were split", "[MixedGradient]")
{
    Model        model;
    ModelVolume *volume = model.add_object()->add_volume(tall_cylinder(), false);
    volume->config.set("extruder", 1);
    const auto on_side = [](const Vec3f &c) { return std::hypot(c.x(), c.y()) > 19.; };
    const auto angle   = [](const Vec3f &c) { return std::atan2(c.y(), c.x()); };

    paint(*volume, 6, [&](const Vec3f &c) { return on_side(c) && std::abs(angle(c)) < 0.3; });
    REQUIRE(gradient_pieces(*volume, 6).pieces.size() == 1);
    paint(*volume, 6, [&](const Vec3f &c) { return on_side(c) && std::abs(std::abs(angle(c)) - 1.) < 0.3; });
    GradientPieces two = gradient_pieces(*volume, 6);
    REQUIRE(two.pieces.size() == 2);
    REQUIRE(two.pieces[0].indices.size() + two.pieces[1].indices.size() == size_t(volume->mmu_segmentation_facets.get_facets(*volume, EnforcerBlockerType(6)).indices.size()));

    // the same numbers for the paint tool, which has its own selector with the same paint
    TriangleSelector selector(volume->mesh());
    selector.deserialize(volume->mmu_segmentation_facets.get_data(), false);
    std::vector<int> patches;
    REQUIRE(selector.connected_patches(EnforcerBlockerType(6), patches) == 2);
    for (int patch = 0; patch < 2; ++patch)
        REQUIRE(size_t(std::count(patches.begin(), patches.end(), patch)) == two.pieces[size_t(patch)].indices.size());
}

TEST_CASE("Gradient lines: a painted flat face runs across", "[MixedGradient]")
{
    Model        model;
    ModelObject &object = *model.add_object();
    ModelVolume *volume = object.add_volume(make_cube(20., 40., 10.), false);
    volume->config.set("extruder", 1);
    // only the top face
    paint(*volume, 6, [](const Vec3f &center) { return center.z() > 9.99f; });
    const std::vector<GradientPieces> parts{gradient_pieces(*volume, 6)};
    REQUIRE(parts.front().pieces.size() == 1);

    // along its longer side
    std::vector<GradientLine> lines = gradient_lines(parts, {Transform3d::Identity()}, Vec3d::UnitZ());
    REQUIRE(lines.size() == 1);
    REQUIRE(lines.front().direction);
    REQUIRE((*lines.front().direction - Vec3d::UnitY()).norm() < 1e-6);
    REQUIRE((near(lines.front().lo, 0.) && near(lines.front().hi, 40.)));

    // it turns with the part
    const Transform3d turned(Eigen::AngleAxisd(0.5 * M_PI, Vec3d::UnitZ()));
    lines = gradient_lines(parts, {turned}, Vec3d::UnitZ());
    REQUIRE((*lines.front().direction + Vec3d::UnitX()).norm() < 1e-6);
    REQUIRE((near(lines.front().lo, 0.) && near(lines.front().hi, 40.)));

    // a square one runs from left to right
    Transform3d square = Transform3d::Identity();
    square.scale(Vec3d(2., 1., 1.));
    lines = gradient_lines(parts, {square}, Vec3d::UnitZ());
    REQUIRE((*lines.front().direction - Vec3d::UnitX()).norm() < 1e-6);

    // one that is painted on its side runs up as before
    lines = gradient_lines(parts, {Transform3d(Eigen::AngleAxisd(0.5 * M_PI, Vec3d::UnitX()))}, Vec3d::UnitZ());
    REQUIRE(!lines.front().direction);

    // a low stripe around the walls is no flat face
    ModelVolume *low = object.add_volume(make_cube(20., 40., 0.5), false);
    low->config.set("extruder", 1);
    paint(*low, 6, [](const Vec3f &center) { return center.z() > 0.01f && center.z() < 0.49f; });
    lines = gradient_lines({gradient_pieces(*low, 6)}, {Transform3d::Identity()}, Vec3d::UnitZ());
    REQUIRE((lines.size() == 1 && !lines.front().direction));

    // too small for its colours: one colour
    Transform3d small = Transform3d::Identity();
    small.scale(0.1);
    lines = gradient_lines(parts, {small}, Vec3d::UnitZ());
    REQUIRE((lines.size() == 1 && !lines.front().direction));
}
