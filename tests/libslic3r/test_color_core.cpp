// Trolli Slicer: the body in one filament inside (color_core).
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/ColorCore.hpp"
#include "libslic3r/ExPolygon.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/TriangleMesh.hpp"

#include <cmath>
#include <vector>

using namespace Slic3r;

namespace {

DynamicPrintConfig two_filaments()
{
    DynamicPrintConfig config = DynamicPrintConfig::full_print_config();
    config.set_num_extruders(2);
    config.set_num_filaments(2);
    config.option<ConfigOptionFloats>("filament_diameter")->values = {1.75, 1.76};
    config.option<ConfigOptionStrings>("filament_colour")->values  = {"#FFFF00", "#FF00FF"};
    config.set("enable_prime_tower", false);
    config.set("layer_height", 0.2);
    config.set("initial_layer_print_height", 0.2);
    for (const char *key : {"line_width", "initial_layer_line_width", "outer_wall_line_width", "inner_wall_line_width", "sparse_infill_line_width",
                            "internal_solid_infill_line_width", "top_surface_line_width"})
        config.set(key, 0.42);
    config.set("wall_loops", 2);
    config.set("top_shell_layers", 5);
    config.set("bottom_shell_layers", 3);
    config.set("top_color_penetration_layers", 5);
    config.set("bottom_color_penetration_layers", 3);
    return config;
}

double area_mm2(const ExPolygons &area)
{
    double sum = 0.;
    for (const ExPolygon &piece : area)
        sum += piece.area();
    return sum * SCALING_FACTOR * SCALING_FACTOR;
}

// A wedge of 41 degrees with a blunt end that comes a little closer to the tip with every layer. Shrinking such an area loses the short
// edge, and growing it again makes a sharp tip where there was none.
TriangleMesh blunt_wedge()
{
    const float          slope = std::tan(float(PI) * 20.5f / 180.f);
    indexed_triangle_set its;
    for (const auto &[z, end] : {std::pair<float, float>{0.f, 2.6f}, {20.f, 1.4f}})
        for (const Vec2f &p : {Vec2f(end, -end * slope), Vec2f(12.f, -12.f * slope), Vec2f(12.f, 12.f * slope), Vec2f(end, end * slope)})
            its.vertices.emplace_back(p.x(), p.y(), z);
    its.indices = {{0, 2, 1}, {0, 3, 2}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}};
    return TriangleMesh(std::move(its));
}

} // namespace

TEST_CASE("The body stays behind the walls and everything around it is solid", "[ColorCore]")
{
    Model        model;
    ModelObject *object = model.add_object();
    object->add_volume(blunt_wedge());
    // between the walls of this one is place for infill, but not for a body. Long, because small areas are solid anyway.
    TriangleMesh fin = make_cube(2.2, 50., 20.);
    fin.translate(20.f, 0.f, 0.f);
    object->add_volume(std::move(fin));
    object->add_instance();

    DynamicPrintConfig config = two_filaments();
    config.set("color_core", true);
    config.set("color_core_filament", 2);
    Print print;
    print.set_status_silent();
    print.apply(model, config);
    print.process();
    REQUIRE(print.objects().size() == 1);

    int with_body = 0, outside = 0, sparse = 0;
    for (const Layer *layer : print.objects().front()->layers())
        for (const LayerRegion *region : layer->regions()) {
            if (region->slices.empty())
                continue;
            if (ColorCore::is_body(region->region().config())) {
                ++with_body;
                // one and a half lines are less than two walls
                const ExPolygons hidden = offset_ex(layer->lslices, -1.5f * float(region->flow(frPerimeter).scaled_width()));
                outside += area_mm2(diff_ex(to_expolygons(region->slices.surfaces), hidden)) > 0.01;
            } else
                for (const Surface &surface : region->fill_surfaces.surfaces)
                    // narrower than half a line is no infill
                    if (surface.surface_type == stInternal)
                        sparse += area_mm2(opening_ex(ExPolygons{surface.expolygon}, 0.25f * float(region->flow(frSolidInfill).scaled_width()))) > 0.1;
        }
    CHECK(with_body > 50);
    CHECK(outside == 0);
    CHECK(sparse == 0);
}
