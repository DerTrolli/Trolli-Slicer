#include "ColorCore.hpp"

#include "ClipperUtils.hpp"
#include "Layer.hpp"
#include "MixedFilament.hpp"
#include "Model.hpp"
#include "Print.hpp"
#include "ShowThrough.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include <tbb/parallel_for.h>

namespace Slic3r::ColorCore {

// color_core_layers can not be negative in the settings
static constexpr int BODY_MARK = -1;

bool is_body(const PrintRegionConfig &config) { return config.color_core_layers.value == BODY_MARK; }

PrintRegionConfig body_config(const PrintRegionConfig &around)
{
    PrintRegionConfig body = around;
    body.color_core.value             = false;
    body.color_core_layers.value      = BODY_MARK;
    body.wall_filament.value          = around.color_core_filament.value;
    body.solid_infill_filament.value  = around.color_core_filament.value;
    // A solid inside prints in the filament of the sparse infill, its top and bottom too.
    if (around.color_core_infill.value || std::abs(around.sparse_infill_density.value - 100.) < EPSILON)
        body.sparse_infill_filament.value = around.color_core_filament.value;
    body.wall_loops.value             = std::max(1, around.color_core_walls.value);
    // Nobody sees its walls, all of them are inner walls.
    body.outer_wall_line_width        = around.inner_wall_line_width;
    body.alternate_extra_wall.value   = false;
    body.only_one_wall_top.value      = false;
    body.only_one_wall_first_layer.value    = false;
    body.extra_perimeters_on_overhangs.value = false;
    body.detect_thin_wall.value       = false;
    body.overhang_reverse.value       = false;
    body.fuzzy_skin.value             = FuzzySkinType::None;
    body.ironing_type.value           = IroningType::NoIroning;
    body.seam_slope_type.value        = SeamScarfType::None;
    body.retract_after_outer_wall.value = false;
    body.top_surface_expansion.value  = 0.;
    return body;
}

std::vector<int> filaments(const ModelObject &object, const DynamicPrintConfig &global)
{
    std::vector<int> out;
    // The first config that has a key decides, like in region_config_from_model_volume().
    const auto add = [&out](const std::vector<const DynamicPrintConfig*> &configs) {
        const auto value = [&configs](const char *key) -> const ConfigOption* {
            for (const DynamicPrintConfig *config : configs)
                if (const ConfigOption *option = config->option(key))
                    return option;
            return nullptr;
        };
        const ConfigOption *on = value("color_core"), *filament = value("color_core_filament");
        if (on != nullptr && filament != nullptr && on->getBool() && filament->getInt() > 0)
            out.emplace_back(filament->getInt());
    };
    for (const ModelVolume *part : object.volumes) {
        if (!part->is_model_part())
            continue;
        std::vector<std::vector<const DynamicPrintConfig*>> stacks{{&part->config.get(), &object.config.get(), &global}};
        for (const auto &range : object.layer_config_ranges)
            stacks.push_back({&range.second.get(), &part->config.get(), &object.config.get(), &global});
        for (std::vector<const DynamicPrintConfig*> &stack : stacks) {
            add(stack);
            stack.insert(stack.begin(), nullptr);
            for (const ModelVolume *modifier : object.volumes)
                if (modifier->is_modifier()) {
                    stack.front() = &modifier->config.get();
                    add(stack);
                }
        }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

namespace {

using LayerRange = PrintObjectRegions::LayerRangeRegions;

bool any_core(const PrintObject &object)
{
    if (object.print()->config().spiral_mode.value)
        return false;
    const auto &ranges = object.shared_regions()->layer_ranges;
    return std::any_of(ranges.begin(), ranges.end(), [](const LayerRange &range) { return !range.core_regions.empty(); });
}

const LayerRange *range_of(const PrintObject &object, const Layer &layer)
{
    for (const LayerRange &range : object.shared_regions()->layer_ranges)
        if (layer.slice_z < range.layer_height_range.second)
            return &range;
    return nullptr;
}

// The body (region id) that lies in each region with the option on: in the parts themselves and in their painted regions.
std::map<int, int> bodies_by_region(const LayerRange &range)
{
    std::map<int, int> out;
    for (const PrintObjectRegions::CoreRegion &core : range.core_regions) {
        const int body = core.region->print_object_region_id();
        out.emplace(range.volume_regions[core.parent].region->print_object_region_id(), body);
        for (const PrintObjectRegions::PaintedRegion &painted : range.painted_regions)
            if (painted.parent == core.parent)
                out.emplace(painted.region->print_object_region_id(), body);
    }
    for (const PrintObjectRegions::FuzzySkinPaintedRegion &fuzzy : range.fuzzy_skin_painted_regions)
        if (const auto it = out.find(fuzzy.parent_print_object_region_id(range)); it != out.end())
            out.emplace(fuzzy.region->print_object_region_id(), it->second);
    return out;
}

// A tenth of the body is left to see behind this many mm of color. Seen from the front that is about a tenth of the transmission
// distance. The most translucent color of the object decides.
double hiding_depth(const PrintObject &object)
{
    const Print               &print        = *object.print();
    const std::vector<double> &tds          = print.transmission_distances();
    const size_t               num_physical = tds.size();
    std::set<int>              faces;
    for (const Layer *layer : object.layers())
        for (const LayerRegion *region : layer->regions())
            if (const PrintRegionConfig &config = region->region().config(); config.color_core.value && !region->slices.empty())
                faces.insert(config.solid_infill_filament.value);
    double depth = 0.;
    for (const int id : faces) {
        std::vector<unsigned int> filaments;
        if (id >= 1 && size_t(id) <= num_physical)
            filaments = {unsigned(id)};
        else if (const MixedFilament *row = print.mixed_filament_manager().mixed_filament_from_id(unsigned(std::max(0, id)), num_physical)) {
            filaments = gradient_stop_ids(*row, num_physical);
            if (filaments.empty())
                filaments = {row->component_a, row->component_b};
        }
        for (const unsigned int filament : filaments)
            if (filament >= 1 && filament <= num_physical)
                depth = std::max(depth, ShowThrough::FRONT_SCALE * tds[filament - 1]);
    }
    return depth > 0. ? std::clamp(depth, 0.2, 1.2) : 0.6;
}

// opening_ex() grows back with mitred corners: from next to nothing it makes a patch that reaches up to three times `delta` out of
// the area, through the walls. An opening never adds anything.
ExPolygons opening_inside(const ExPolygons &area, float delta) { return intersection_ex(opening_ex(area, delta), area); }

// The part of `area` that has enough layers of the object above and below it: `layers`, or 0 for as many as `depth` needs.
// The lines that hang over the layer below have to lie on something at their ends, that strip (`line` wide lines) is left out too.
ExPolygons deep_enough(const PrintObject &object, size_t layer_id, ExPolygons area, int layers, double depth, float line)
{
    ExPolygons hanging;
    if (layer_id > 0)
        if (hanging = opening_ex(diff_ex(area, object.get_layer(int(layer_id) - 1)->lslices), 0.5f * line); !hanging.empty())
            hanging = offset_ex(hanging, float(scale_(BRIDGE_INFILL_MARGIN)) + line);
    for (const bool up : {true, false}) {
        double covered = 0.;
        for (size_t k = 1; !area.empty() && (layers > 0 ? int(k) <= layers : covered < depth - EPSILON); ++k) {
            if (up ? layer_id + k >= object.layer_count() : k > layer_id)
                return {};
            const Layer &other = *object.get_layer(int(up ? layer_id + k : layer_id - k));
            area     = intersection_ex(area, other.lslices);
            covered += other.height;
        }
    }
    return hanging.empty() ? area : diff_ex(area, hanging);
}

} // namespace

void carve(PrintObject &object, const std::function<void()> &throw_on_cancel)
{
    if (!any_core(object))
        return;
    const double depth = hiding_depth(object);

    tbb::parallel_for(tbb::blocked_range<size_t>(0, object.layer_count()), [&object, &throw_on_cancel, depth](const tbb::blocked_range<size_t> &range) {
        for (size_t layer_id = range.begin(); layer_id < range.end(); ++layer_id) {
            throw_on_cancel();
            Layer            &layer = *object.get_layer(int(layer_id));
            const LayerRange *parts = range_of(object, layer);
            if (parts == nullptr || parts->core_regions.empty())
                continue;

            // what is around the body, and how thick its walls are
            const std::map<int, int>  bodies = bodies_by_region(*parts);
            ExPolygons                around;
            std::map<int, ExPolygons> around_body, by_layers;
            std::vector<const LayerRegion*> regions;
            float                     walls = 0.f, more_walls = 0.f, line = 0.f, core_line = 0.f;
            for (const auto &[region_id, body_id] : bodies) {
                const LayerRegion &region = *layer.get_region(region_id);
                if (region.slices.empty())
                    continue;
                const Flow outer = region.flow(frExternalPerimeter), inner = region.flow(frPerimeter);
                const int  loops = std::max(1, region.region().config().wall_loops.value);
                const auto width = [&outer, &inner](int count) {
                    return 0.5f * float(outer.scaled_width() + outer.scaled_spacing()) + float(count - 1) * float(inner.scaled_spacing());
                };
                walls      = std::max(walls, width(loops));
                more_walls = std::max(more_walls, width(loops + loops % 2));
                regions.emplace_back(&region);
                line      = std::max(line, float(inner.scaled_width()));
                core_line = std::max(core_line, float(layer.get_region(body_id)->flow(frPerimeter).scaled_width()));
                append(around, to_expolygons(region.slices.surfaces));
                append(around_body[body_id], to_expolygons(region.slices.surfaces));
                append(by_layers[std::max(0, region.region().config().color_core_layers.value)], to_expolygons(region.slices.surfaces));
            }
            if (around.empty())
                continue;

            // Where regions with walls of their own share a piece, each makes its loops from both sides of its strip around the
            // body. Lines of a fixed width only fit in there in pairs.
            const bool classic  = object.config().wall_generator.value == PerimeterGeneratorType::Classic;
            const auto in_pairs = [&regions, classic](const ExPolygon &piece) {
                const LayerRegion *first = nullptr;
                for (const LayerRegion *region : regions) {
                    if (!classic || (first != nullptr && Layer::is_perimeter_compatible(first->region(), region->region())) ||
                        intersection_ex(ExPolygons{piece}, to_expolygons(region->slices.surfaces)).empty())
                        continue;
                    if (first != nullptr)
                        return true;
                    first = region;
                }
                return false;
            };
            const float smear = float(10. * SCALED_EPSILON);
            ExPolygons  inside;
            for (const ExPolygon &piece : closing_ex(around, smear))
                append(inside, offset_ex(piece, more_walls > walls && in_pairs(piece) ? -more_walls : -walls));
            ExPolygons  body;
            if (by_layers.size() == 1)
                body = deep_enough(object, layer_id, inside, by_layers.begin()->first, depth, line);
            else {
                for (const auto &[layers, area] : by_layers)
                    append(body, deep_enough(object, layer_id, intersection_ex(inside, offset_ex(area, smear)), layers, depth, line));
                body = union_safety_offset_ex(body);
            }
            if (body.empty())
                continue;
            // No line of color fits between the walls and the body: the body takes that place.
            body = diff_ex(inside, opening_ex(diff_ex(inside, body), 0.5f * line));
            // at least two of its own walls side by side, and no crumbs
            body = opening_inside(body, core_line);
            body.erase(std::remove_if(body.begin(), body.end(), [](const ExPolygon &piece) { return piece.area() < sqr(scale_(1.5)); }), body.end());
            if (body.empty())
                continue;

            for (const auto &item : bodies)
                if (LayerRegion &region = *layer.get_region(item.first); !region.slices.empty())
                    region.slices.set(opening_ex(diff_ex(to_expolygons(region.slices.surfaces), body), scaled<float>(5. * EPSILON)), stInternal);
            if (around_body.size() == 1)
                layer.get_region(around_body.begin()->first)->slices.set(std::move(body), stInternal);
            else
                for (const auto &[body_id, area] : around_body) {
                    const ExPolygons its = closing_ex(area, float(10. * SCALED_EPSILON));
                    layer.get_region(body_id)->slices.set(intersection_ex(body, its), stInternal);
                    body = diff_ex(body, its);
                }
        }
    });
}

// Makes the sparse infill in `solid` solid.
static void make_solid(LayerRegion &region, const ExPolygons &solid, float line)
{
    if (solid.empty())
        return;
    Surfaces out;
    for (Surface &surface : region.fill_surfaces.surfaces) {
        ExPolygons part;
        if (surface.surface_type == stInternal)
            // not the narrow steps of a slope, those lie on the walls
            part = opening_inside(intersection_ex(surface.expolygon, solid), 0.25f * line);
        if (part.empty()) {
            out.emplace_back(std::move(surface));
            continue;
        }
        // the lines need something to hold on to
        part = intersection_ex(offset_ex(part, line), surface.expolygon);
        surfaces_append(out, opening_inside(diff_ex(surface.expolygon, part), 0.25f * line), surface);
        Surface closed      = surface;
        closed.surface_type = stInternalSolid;
        surfaces_append(out, std::move(part), closed);
    }
    region.fill_surfaces.surfaces = std::move(out);
}

void close(PrintObject &object, const std::function<void()> &throw_on_cancel)
{
    if (!any_core(object))
        return;

    std::vector<ExPolygons> bodies(object.layer_count());
    tbb::parallel_for(tbb::blocked_range<size_t>(0, bodies.size()), [&object, &bodies](const tbb::blocked_range<size_t> &range) {
        for (size_t layer_id = range.begin(); layer_id < range.end(); ++layer_id) {
            for (const LayerRegion *region : object.get_layer(int(layer_id))->regions())
                if (is_body(region->region().config()))
                    append(bodies[layer_id], to_expolygons(region->slices.surfaces));
            if (bodies[layer_id].size() > 1)
                bodies[layer_id] = union_safety_offset_ex(bodies[layer_id]);
        }
    });

    tbb::parallel_for(tbb::blocked_range<size_t>(0, bodies.size()), [&object, &bodies, &throw_on_cancel](const tbb::blocked_range<size_t> &range) {
        for (size_t layer_id = range.begin(); layer_id < range.end(); ++layer_id) {
            throw_on_cancel();
            Layer &layer = *object.get_layer(int(layer_id));
            for (LayerRegion *region : layer.regions()) {
                const PrintRegionConfig &config = region->region().config();
                const bool               body   = is_body(config);
                if ((!body && !config.color_core.value) || region->fill_surfaces.empty())
                    continue;
                const ExPolygons fill = to_expolygons(region->fill_surfaces.surfaces);
                // Around a body everything is solid. Where no body fits in (narrow strips, the end of a modifier), sparse infill would be
                // seen through the walls.
                ExPolygons       deep;
                if (body) {
                    deep = fill;
                    for (int k = 1; k <= config.color_core_shell_layers.value && !deep.empty(); ++k) {
                        deep = layer_id + k < bodies.size() ? intersection_ex(deep, bodies[layer_id + k]) : ExPolygons();
                        deep = int(layer_id) >= k ? intersection_ex(deep, bodies[layer_id - k]) : ExPolygons();
                    }
                }
                make_solid(*region, deep.empty() ? fill : diff_ex(fill, deep), float(region->flow(frSolidInfill).scaled_spacing()));
            }
        }
    });
}

} // namespace Slic3r::ColorCore
