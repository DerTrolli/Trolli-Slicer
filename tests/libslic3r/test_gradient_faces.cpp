// Trolli Slicer: the layers under the faces of a gradient in a sliced object (gradient_face_layers).
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/ExtrusionEntityCollection.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/Print.hpp"

#include <map>
#include <string>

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
void slice_cube(Print &print, Model &model, const DynamicPrintConfig &config, double degrees)
{
    ModelObject *object = model.add_object();
    ModelVolume *volume = object->add_volume(make_cube(20., 20., 6.));
    const double turn   = degrees * M_PI / 180.;
    volume->mmu_segmentation_facets.set_gradient_anchors("4:" + std::to_string(std::sin(turn)) + ",0," + std::to_string(std::cos(turn)));
    object->config.set("extruder", 4);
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
