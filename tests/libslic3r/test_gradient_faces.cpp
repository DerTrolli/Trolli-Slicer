// Trolli Slicer: the layers under the faces of a gradient in a sliced object (gradient_face_layers).
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/ExtrusionEntityCollection.hpp"
#include "libslic3r/FaceStack.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/Print.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

using namespace Slic3r;

namespace {

struct NoAutomaticMixes
{
    const bool before = MixedFilamentManager::auto_generate_enabled();
    NoAutomaticMixes() { MixedFilamentManager::set_auto_generate_enabled(false); }
    ~NoAutomaticMixes() { MixedFilamentManager::set_auto_generate_enabled(before); }
};

// Yellow, cyan and magenta; filament 4 is the gradient from yellow over cyan to magenta.
DynamicPrintConfig gradient_config(int face_layers)
{
    DynamicPrintConfig config = DynamicPrintConfig::full_print_config();
    config.set_num_extruders(3);
    config.set_num_filaments(3);
    config.option<ConfigOptionFloats>("filament_diameter")->values = {1.75, 1.75, 1.75};
    config.option<ConfigOptionStrings>("filament_colour")->values  = {"#FAE727", "#00C3FF", "#F54399"};
    config.option<ConfigOptionFloats>("filament_transmission_distance", true)->values = {9.5, 5.5, 5.5};
    config.set("mixed_filament_definitions", std::string("1,2,1,1,50,0,g123,w,m0,z2,xa0,xb0,d0,o0,u1,cm3,r1/0.9900/0.0100"));
    config.set("dithering_local_z_mode", true);
    config.set("layer_height", 0.2);
    config.set("initial_layer_print_height", 0.2);
    config.set("top_shell_layers", 5);
    config.set("enable_prime_tower", false);
    config.set("gradient_face_layers", face_layers);
    config.set("gradient_face_blend", 4.);
    return config;
}

// A flat box; its gradient is tilted by `degrees`, the box is not.
// With `upper` >= 0 a modifier sets gradient_face_layers in the upper two layers.
void slice_cube(Print &print, Model &model, const DynamicPrintConfig &config, double degrees, int upper = -1)
{
    ModelObject *object = model.add_object();
    ModelVolume *volume = object->add_volume(make_cube(20., 20., 6.));
    const double turn   = degrees * M_PI / 180.;
    volume->mmu_segmentation_facets.set_gradient_anchors("4:" + std::to_string(std::sin(turn)) + ",0," + std::to_string(std::cos(turn)));
    object->config.set("extruder", 4);
    if (upper >= 0) {
        TriangleMesh mesh = make_cube(24., 24., 5.);
        mesh.translate(-2., -2., 5.6);
        ModelVolume *modifier = object->add_volume(std::move(mesh), ModelVolumeType::PARAMETER_MODIFIER);
        modifier->config.set("gradient_face_layers", upper);
    }
    object->add_instance();
    print.set_status_silent();
    print.apply(model, config);
    print.process();
}

// The filaments of the solid infill of a layer, and how many separate areas they print.
std::map<unsigned int, int> filaments_of(const Layer &layer)
{
    std::map<unsigned int, int> out;
    for (const LayerRegion *region : layer.regions())
        for (const ExtrusionEntity *entity : region->fills.entities)
            if (const auto *part = dynamic_cast<const ExtrusionEntityCollection*>(entity); part != nullptr && is_solid_infill(part->role()) && part->filament_override > 0 && part->entities.size() > 1) // not the gaps in the corners
                ++out[part->filament_override];
    return out;
}

// Millimetres of solid infill in every filament
std::map<unsigned int, double> lengths_of(const Layer &layer)
{
    std::map<unsigned int, double> out;
    for (const LayerRegion *region : layer.regions())
        for (const ExtrusionEntity *entity : region->fills.entities)
            if (const auto *part = dynamic_cast<const ExtrusionEntityCollection*>(entity); part != nullptr && is_solid_infill(part->role()))
                for (const ExtrusionEntity *line : part->flatten().entities)
                    out[part->filament_override] += unscale<double>(line->length());
    return out;
}

} // namespace

TEST_CASE("Gradient faces: an upright gradient has one filament per layer under the top", "[GradientFaces]")
{
    NoAutomaticMixes   no_mixes;
    DynamicPrintConfig config = gradient_config(4);
    config.set("gradient_face_blend", 0.);
    // repeats every 15 mm, so that the top lies between two filaments
    config.set("mixed_filament_definitions", std::string("1,2,1,1,50,0,g123,w,m0,z2,xa0,xb0,d0,o0,u1,cm3,r1/0.9900/0.0100,q1/15.000"));
    Print print;
    Model model;
    slice_cube(print, model, config, 0.);
    REQUIRE(print.objects().size() == 1);
    const PrintObject &object = *print.objects().front();
    REQUIRE(object.has_gradient_filaments());
    for (size_t depth = 0; depth < 4; ++depth) {
        const std::map<unsigned int, int> filaments = filaments_of(*object.layers()[object.layer_count() - 1 - depth]);
        CHECK(filaments.size() == 1);
        CHECK((filaments.empty() ? 0 : filaments.begin()->second) == 1);
    }
}

TEST_CASE("Gradient faces: a new color or setting plans the faces again", "[GradientFaces]")
{
    NoAutomaticMixes no_mixes;
    for (const int layers : {0, 4}) {
        Print              print;
        Model              model;
        DynamicPrintConfig config = gradient_config(layers);
        slice_cube(print, model, config, 45.);
        REQUIRE(print.objects().size() == 1);
        // the settings as they are after the first time, like the window does it
        config = print.full_print_config();
        print.apply(model, config);
        REQUIRE(print.objects().front()->is_step_done(posInfill));
        config.option<ConfigOptionStrings>("filament_colour")->values[1] = "#0078BF";
        print.apply(model, config);
        CHECK(print.objects().front()->is_step_done(posSlice));
        CHECK(print.objects().front()->is_step_done(posInfill) == (layers == 0));
        print.process();

        config.set("gradient_face_layers", 3);
        print.apply(model, config);
        CHECK(print.objects().front()->is_step_done(posPerimeters));
        CHECK(! print.objects().front()->is_step_done(posInfill));
        print.process();

        // only the travels
        config.set("gradient_face_travel", 5.);
        print.apply(model, config);
        CHECK(print.objects().front()->is_step_done(posInfill));
    }
}

TEST_CASE("Gradient faces: the region with the face decides about the layers under it", "[GradientFaces]")
{
    NoAutomaticMixes no_mixes;
    // a cube with one setting everywhere, and the setting of a cube with another one in its upper two layers
    for (const auto &[everywhere, below, above] : {std::array{0, 4, 0}, std::array{4, 0, 4}, std::array{2, 4, 2}}) {
        Print one, two;
        Model model_one, model_two;
        slice_cube(one, model_one, gradient_config(everywhere), 45.);
        slice_cube(two, model_two, gradient_config(below), 45., above);
        const PrintObject &expected = *one.objects().front(), &object = *two.objects().front();
        REQUIRE(object.num_printing_regions() == 2);
        REQUIRE(object.layer_count() == expected.layer_count());
        for (size_t depth = 0; depth < 4; ++depth) {
            const auto wanted = lengths_of(*expected.layers()[object.layer_count() - 1 - depth]);
            const auto found  = lengths_of(*object.layers()[object.layer_count() - 1 - depth]);
            CHECK(! wanted.empty());
            CHECK(found.size() == wanted.size());
            for (const auto &[filament, length] : wanted)
                CHECK((found.count(filament) > 0 && std::abs(found.at(filament) - length) < 2.));
        }
    }
}

TEST_CASE("Gradient faces: the filaments count as much as in the walls", "[GradientFaces]")
{
    NoAutomaticMixes no_mixes;
    int              others = 0; // places where the TDs of the two filaments alone would give another order
    for (const std::vector<double> &tds : {std::vector<double>{20., 4., 1.}, std::vector<double>{0., 5.5, 1.5}})
        for (const char *repeat : {"13.000", "14.000", "15.000", "16.000", "17.000"}) {
            DynamicPrintConfig config = gradient_config(4);
            config.set("gradient_face_blend", 0.);
            config.option<ConfigOptionFloats>("filament_transmission_distance")->values = tds;
            config.set("mixed_filament_definitions", std::string("1,2,1,1,50,0,g123,w,m0,z2,xa0,xb0,d0,o0,u1,cm3,r1/0.9900/0.0100,q1/") + repeat);
            Print print;
            Model model;
            slice_cube(print, model, config, 0.);
            const PrintObject                   &object = *print.objects().front();
            const MixedGradient::GradientCourse &course = object.gradient_courses().begin()->second.front().course;
            const double                         s      = course.s_at(10., 10., object.layers().back()->slice_z);
            const long                           k      = course.segment_at(s);
            const unsigned int                   a      = std::min(course.from(k), course.to(k)), b = std::max(course.from(k), course.to(k));
            const bool                           turned = course.from(k) > course.to(k);
            const double                         seen   = turned ? 1. - course.seen_to(s, k) : course.seen_to(s, k);
            if (!(tds[a - 1] > 0.))
                continue; // not planned
            ShowThrough::Rgb first, second;
            REQUIRE(ShowThrough::parse_colour(config.option<ConfigOptionStrings>("filament_colour")->values[a - 1], first));
            REQUIRE(ShowThrough::parse_colour(config.option<ConfigOptionStrings>("filament_colour")->values[b - 1], second));
            const auto table = [&](double strength_a, double strength_b) {
                return FaceStack::make_table(first, tds[a - 1], second, tds[b - 1], 0.2, 4, 0., 0., true,
                                             [&](double x) { return MixedGradient::printed_share(x, strength_a, strength_b); });
            };
            const auto             pair   = MixedGradient::strengths_of({tds[a - 1], tds[b - 1]});
            const FaceStack::Table wanted = table(turned ? course.strength_to(k) : course.strength_from(k), turned ? course.strength_from(k) : course.strength_to(k));
            others += wanted.at(seen) != table(pair[0], pair[1]).at(seen);
            for (int depth = 0; depth < 4; ++depth) {
                const std::map<unsigned int, int> filaments = filaments_of(*object.layers()[object.layer_count() - 1 - size_t(depth)]);
                CHECK(filaments.size() == 1);
                CHECK((filaments.empty() ? 0 : filaments.begin()->first) == (wanted.second(seen, depth, 0) ? b : a));
            }
        }
    CHECK(others > 0);
}
