#include "ShowThroughScan.hpp"

#include "ClipperUtils.hpp"
#include "Layer.hpp"
#include "MixedFilament.hpp"
#include "Model.hpp"
#include "ColorCore.hpp"
#include "Print.hpp"

#include <limits>
#include <set>

namespace Slic3r {

using ShowThrough::Kind;
using ShowThrough::Look;
using ShowThrough::Plastic;

namespace {

double mm2(const ExPolygons &area)
{
    double sum = 0.;
    for (const ExPolygon &island : area)
        sum += island.area();
    return sum * SCALING_FACTOR * SCALING_FACTOR;
}

// Behind this many mm of the filament nothing is worth a hint any more.
double reach_of(const Plastic &plastic) { return plastic.known() ? std::min(3., 1.5 * ShowThrough::FRONT_SCALE * plastic.td) : 0.; }

} // namespace

std::vector<Look> show_through_hints(const Print &print, const std::vector<Plastic> &plastics)
{
    const size_t                num_physical = plastics.size();
    const MixedFilamentManager &mixed        = print.mixed_filament_manager();
    // The filaments that can lie at the surface: of a gradient all, one after the other. Empty for other mixes.
    const auto filaments_of = [&](int id) -> std::vector<unsigned int> {
        if (id < 1)
            return {};
        if (size_t(id) <= num_physical)
            return {unsigned(id)};
        const MixedFilament *row = mixed.mixed_filament_from_id(unsigned(id), num_physical);
        return row == nullptr ? std::vector<unsigned int>() : gradient_stop_ids(*row, num_physical);
    };
    const auto reach = [&](const std::vector<unsigned int> &filaments) {
        double most = 0.;
        for (const unsigned int filament : filaments)
            if (filament >= 1 && filament <= num_physical)
                most = std::max(most, reach_of(plastics[filament - 1]));
        return most;
    };

    std::vector<Look> looks;
    if (num_physical < 2 || print.config().spiral_mode.value)
        return looks;
    const auto add = [&looks](Kind kind, const std::vector<unsigned int> &fronts, unsigned int behind, double depth, double area) {
        for (const unsigned int front : fronts)
            looks.push_back({kind, front, behind, depth, area / double(fronts.size())});
    };

    for (const PrintObject *object : print.objects()) {
        if (object->get_shared_object() != nullptr || object->layer_count() == 0)
            continue; // a copy of another object
        // Other mixes change their filament from layer to layer on purpose, what is behind is part of the mix.
        bool other_mix = false;
        for (const ModelVolume *volume : object->model_object()->volumes)
            for (const int id : volume->get_extruders())
                other_mix |= id > int(num_physical) && filaments_of(id).empty();
        if (other_mix)
            continue;

        std::set<int> used;
        for (size_t region_id = 0; region_id < object->num_printing_regions(); ++region_id) {
            const PrintRegionConfig &config = object->printing_region(region_id).config();
            used.insert({config.wall_filament.value, config.solid_infill_filament.value, config.sparse_infill_filament.value});
            if (config.color_core.value)
                used.insert(config.color_core_filament.value);
        }
        if (used.size() < 2)
            continue;

        const size_t layer_count = object->layer_count();
        for (size_t region_id = 0; region_id < object->num_printing_regions(); ++region_id) {
            const PrintRegion       &region = object->printing_region(region_id);
            const PrintRegionConfig &config = region.config();
            if (ColorCore::is_body(config))
                continue; // the colors of the model lie around it

            // infill behind the walls
            const std::vector<unsigned int> walls = filaments_of(config.wall_filament.value);
            const int                       infill = config.color_core.value ? config.color_core_filament.value : config.sparse_infill_filament.value;
            if (config.wall_loops.value > 0 && config.sparse_infill_density.value > 0. && infill != config.wall_filament.value &&
                infill >= 1 && size_t(infill) <= num_physical && reach(walls) > 0.) {
                const double height = object->config().layer_height.value;
                const double depth  = region.flow(*object, frExternalPerimeter, height).width() +
                                     (config.wall_loops.value - 1) * region.flow(*object, frPerimeter, height).spacing();
                double       side   = 0.; // mm2 of walls with infill behind them
                for (size_t i = 0; i < layer_count && depth < reach(walls); ++i) {
                    const Layer       *layer  = object->get_layer(int(i));
                    const LayerRegion *layerm = layer->regions()[region_id];
                    for (const Surface &surface : layerm->fill_surfaces.surfaces)
                        if (surface.surface_type == stInternal)
                            side += surface.expolygon.contour.length() * SCALING_FACTOR * layer->height;
                }
                add(Kind::Infill, walls, unsigned(infill), depth, side);
            }

            // what lies behind the top and bottom faces
            const std::vector<unsigned int> faces = filaments_of(config.solid_infill_filament.value);
            const double                    deep  = reach(faces);
            const auto                      shell = [&config](Kind kind) -> std::pair<int, double> { // layers and mm that are solid
                if (config.sparse_infill_density.value > 99.9)
                    return {std::numeric_limits<int>::max(), 0.};
                return kind == Kind::Top ? std::pair<int, double>(config.top_shell_layers.value, config.top_shell_thickness.value) :
                                           std::pair<int, double>(config.bottom_shell_layers.value, config.bottom_shell_thickness.value);
            };
            for (size_t i = 0; i < layer_count && deep > 0.; ++i)
                for (const Kind kind : {Kind::Top, Kind::Bottom}) {
                    const auto [solid_layers, solid_mm] = shell(kind);
                    const Layer             *layer    = object->get_layer(int(i));
                    const SurfaceCollection &surfaces = layer->regions()[region_id]->slices;
                    // without the narrow rims of slopes, which lie on walls
                    ExPolygons rest = to_expolygons(kind == Kind::Top ? surfaces.filter_by_type(stTop) : surfaces.filter_by_types({stBottom, stBottomBridge}));
                    if (!rest.empty())
                        rest = opening_ex(rest, float(scale_(1.)));
                    double depth    = layer->height; // of solid plastic
                    double distance = depth;
                    for (size_t k = 1; !rest.empty() && distance < deep && (kind == Kind::Top ? k <= i : i + k < layer_count); ++k) {
                        const Layer *next = object->get_layer(int(kind == Kind::Top ? i - k : i + k));
                        ExPolygons   same;
                        for (size_t other_id = 0; other_id < object->num_printing_regions(); ++other_id) {
                            const LayerRegion *other = next->regions()[other_id];
                            if (other->slices.empty())
                                continue;
                            // Paint reaches less far to the side from layer to layer. Those rims lie behind the walls.
                            const ExPolygons part = opening_ex(intersection_ex(rest, to_expolygons(other->slices.surfaces)), float(scale_(1.)));
                            const int        id   = other->region().config().solid_infill_filament.value;
                            if (id == config.solid_infill_filament.value)
                                append(same, part);
                            else if (id >= 1 && size_t(id) <= num_physical && !part.empty()) // a gradient behind: no hint
                                add(kind, faces, unsigned(id), depth, mm2(part));
                        }
                        rest = union_ex(same);
                        // deeper down is sparse infill, which hides little
                        if (int(k) < solid_layers || distance < solid_mm - EPSILON)
                            depth += next->height;
                        distance += next->height;
                    }
                }
        }
    }
    return ShowThrough::choose(looks, plastics);
}

} // namespace Slic3r
