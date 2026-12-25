// Trolli Slicer: the body in one filament inside (color_core), and faces that keep their color for some layers (color_face_layers).
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/ColorCore.hpp"
#include "libslic3r/ExPolygon.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleSelector.hpp"

#include <algorithm>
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

// mm2 with walls in this filament, in every layer
std::vector<double> area_of_filament(const PrintObject &object, int filament)
{
    std::vector<double> out;
    for (const Layer *layer : object.layers()) {
        double sum = 0.;
        for (const LayerRegion *region : layer->regions())
            if (region->region().config().wall_filament.value == filament)
                sum += area_mm2(to_expolygons(region->slices.surfaces));
        out.emplace_back(sum);
    }
    return out;
}

// An uneven pentagon that gets smaller towards the top: every width of the inside comes by, also those next to nothing.
TriangleMesh uneven_spire()
{
    const std::vector<Vec2f> outline = {{0.f, 0.f}, {9.f, -1.f}, {13.f, 3.f}, {6.f, 6.5f}, {-1.f, 4.f}};
    const Vec2f              centre(5.4f, 2.6f);
    const int                n = int(outline.size());
    indexed_triangle_set     its;
    for (const auto &[z, scale] : {std::pair<float, float>{0.f, 1.f}, {40.f, 0.3f}})
        for (const Vec2f &p : outline) {
            const Vec2f q = centre + (p - centre) * scale;
            its.vertices.emplace_back(q.x(), q.y(), z);
        }
    for (int i = 0; i < n; ++i) {
        const int k = (i + 1) % n;
        its.indices.emplace_back(i, k, n + k);
        its.indices.emplace_back(i, n + k, n + i);
        if (i > 0 && k > 0) {
            its.indices.emplace_back(0, k, i);
            its.indices.emplace_back(n, n + i, n + k);
        }
    }
    return TriangleMesh(std::move(its));
}

} // namespace

TEST_CASE("Faces keep their color straight down for color_face_layers", "[ColorCore][ColorFace]")
{
    // yellow cube, sides painted magenta
    Model        model;
    ModelObject *object = model.add_object();
    ModelVolume *volume = object->add_volume(make_cube(20., 20., 10.));
    object->add_instance();
    TriangleSelector            selector(volume->mesh());
    const indexed_triangle_set &its = volume->mesh().its;
    for (size_t i = 0; i < its.indices.size(); ++i) {
        const auto &f = its.indices[i];
        const float a = its.vertices[f(0)].z(), b = its.vertices[f(1)].z(), c = its.vertices[f(2)].z();
        if (a != b || b != c)
            selector.set_facet(int(i), EnforcerBlockerType(2));
    }
    volume->mmu_segmentation_facets.set(selector);

    DynamicPrintConfig config = two_filaments();
    Print              print;
    print.set_status_silent();
    std::vector<std::vector<double>> yellow;
    for (const int layers : {0, 8, 0}) {
        config.set("color_face_layers", layers);
        print.apply(model, config);
        print.process();
        REQUIRE(print.objects().size() == 1);
        yellow.emplace_back(area_of_filament(*print.objects().front(), 1));

        const PrintObject &sliced = *print.objects().front();
        const int          count  = int(sliced.layer_count());
        REQUIRE(count == 50);
        if (layers == 0)
            continue;
        for (int k = 0; k < layers; ++k)
            for (const int layer_id : {k, count - 1 - k})
                for (const LayerRegion *region : sliced.get_layer(layer_id)->regions())
                    CHECK(std::none_of(region->fill_surfaces.surfaces.begin(), region->fill_surfaces.surfaces.end(),
                                       [](const Surface &surface) { return surface.surface_type == stInternal; }));
    }

    const std::vector<double> &off = yellow[0], &on = yellow[1];
    const int                  top = int(off.size()) - 1;
    // off: every layer is narrower, and the color ends after the paint penetration
    CHECK(off[top - 2] < off[top - 1] - 10.);
    CHECK(off[top - 4] < off[top - 3] - 10.);
    // on: the second layer as before, and all the others like it
    CHECK(std::abs(on[top] - off[top]) < 0.01);
    CHECK(std::abs(on[top - 1] - off[top - 1]) < 0.01);
    CHECK(std::abs(on[1] - off[1]) < 0.01);
    for (int k = 2; k < 8; ++k) {
        CHECK(std::abs(on[top - k] - on[top - 1]) < 0.01);
        CHECK(std::abs(on[k] - on[1]) < 0.01);
    }
    CHECK(on[top - 8] < on[top - 1] - 10.);
    // off again: nothing is left behind
    REQUIRE(yellow[2].size() == off.size());
    for (size_t i = 0; i < off.size(); ++i)
        CHECK(std::abs(yellow[2][i] - off[i]) < 0.01);
}

TEST_CASE("The body stays behind the walls and everything around it is solid", "[ColorCore]")
{
    Model        model;
    ModelObject *object = model.add_object();
    object->add_volume(uneven_spire());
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
