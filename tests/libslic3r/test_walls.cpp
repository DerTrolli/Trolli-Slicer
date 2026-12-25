#include <catch2/catch_test_macros.hpp>

#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/ExtrusionEntityCollection.hpp"
#include "libslic3r/GCode/GCodeProcessor.hpp"
#include "libslic3r/GCode/SeamPlacer.hpp"
#include "libslic3r/GCodeReader.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/TriangleMesh.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>

// Trolli Slicer: retract_after_outer_wall, small_support_perimeter_speed, top_surface_expansion and seam_embedded_headroom.
using namespace Slic3r;

namespace {

using Items = std::map<std::string, std::string>;

DynamicPrintConfig walls_config(const Items &items)
{
    const FullPrintConfig &defaults = FullPrintConfig::defaults();
    DynamicPrintConfig     config;
    config.apply(static_cast<const PrintObjectConfig &>(defaults), true);
    config.apply(static_cast<const PrintRegionConfig &>(defaults), true);
    config.apply(static_cast<const PrintConfig &>(defaults), true);
    Items all{{"layer_height", "0.2"}, {"initial_layer_print_height", "0.2"}, {"machine_start_gcode", ""}, {"machine_end_gcode", ""},
              {"skirt_loops", "0"}, {"brim_type", "no_brim"}, {"wipe", "0"}, {"z_hop", "0"}, {"sparse_infill_density", "0%"}};
    for (const auto &[key, value] : items)
        all[key] = value;
    for (const auto &[key, value] : all)
        config.set_deserialize_strict(key, value);
    return config;
}

struct Sliced
{
    Model model;
    Print print;
    std::string gcode()
    {
        const boost::filesystem::path temp = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path();
        GCodeProcessorResult          result;
        const std::string             path = print.export_gcode(temp.string(), &result, nullptr);
        std::string                   text;
        {
            std::ifstream in(path);
            text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        boost::filesystem::remove(path);
        return text;
    }
};

// one object of several parts, every part after the first has one more wall than the one before
void slice(Sliced &out, const std::vector<TriangleMesh> &parts, const DynamicPrintConfig &config)
{
    ModelObject *object = out.model.add_object();
    object->name        = "walls";
    for (size_t i = 0; i < parts.size(); ++i) {
        ModelVolume *volume = object->add_volume(parts[i]);
        if (i > 0)
            volume->config.set_key_value("wall_loops", new ConfigOptionInt(2 + int(i)));
    }
    object->add_instance()->set_offset(Vec3d(100., 100., 0.));
    object->ensure_on_bed();
    out.print.set_status_silent();
    out.print.apply(out.model, config);
    out.print.process();
}

TriangleMesh box(float x, float y, float z, float dx, float dy, float dz)
{
    TriangleMesh mesh = make_cube(dx, dy, dz);
    mesh.translate(x, y, z);
    return mesh;
}

struct Printed
{
    ExtrusionRole role;
    double        z, length, speed;
    double        travel, retracted; // on the way to this line
    std::vector<Vec2d> points;
};

// every extrusion between two travels
std::vector<Printed> lines_of(const std::string &gcode, const DynamicPrintConfig &config)
{
    std::vector<Printed> out;
    const std::string &tag  = GCodeProcessor::reserved_tag(GCodeProcessor::ETags::Role);
    ExtrusionRole      role = erNone;
    double             travel = 0., retracted = 0.;
    bool               open = false;
    GCodeReader        reader;
    reader.apply_config(config);
    reader.parse_buffer(gcode, [&](GCodeReader &self, const GCodeReader::GCodeLine &line) {
        const std::string comment(line.comment());
        if (comment.find(tag) == 0)
            role = ExtrusionEntity::string_to_role(comment.substr(tag.size()));
        const double way = line.dist_XY(self);
        if (line.extruding(self) && way > EPSILON) {
            if (!open || out.back().role != role)
                out.push_back({role, double(line.new_Z(self)), 0., double(line.new_F(self)) / 60., travel, retracted, {Vec2d(self.x(), self.y())}});
            out.back().length += way;
            out.back().points.emplace_back(line.new_X(self), line.new_Y(self));
            open   = true;
            travel = retracted = 0.;
        } else {
            if (line.retracting(self))
                retracted -= line.dist_E(self);
            travel += way;
            if (way > EPSILON)
                open = false;
        }
    });
    return out;
}

} // namespace

TEST_CASE("Retract after outer wall", "[walls]")
{
    const Items common{{"wall_loops", "3"}, {"wall_sequence", "inner-outer-inner wall"}, {"top_shell_layers", "0"}, {"bottom_shell_layers", "0"},
                       {"retraction_length", "0.8"}, {"retraction_minimum_travel", "5"}, {"retract_when_changing_layer", "0"}};
    SECTION("only the short way off the outer wall")
    {
        for (const char *generator : {"classic", "arachne"})
            for (const bool on : {false, true}) {
                Items items(common);
                items["wall_generator"]           = generator;
                items["retract_after_outer_wall"] = on ? "1" : "0";
                const DynamicPrintConfig config = walls_config(items);
                Sliced                   sliced;
                slice(sliced, {make_cube(10., 10., 1.)}, config);
                const std::vector<Printed> lines = lines_of(sliced.gcode(), config);
                size_t                  off = 0, others = 0;
                for (size_t i = 1; i < lines.size(); ++i) {
                    if (lines[i].travel >= 5. || lines[i].travel < 0.05)
                        continue;
                    const bool leaves = lines[i - 1].role == erExternalPerimeter;
                    ++(leaves ? off : others);
                    CHECK(std::abs(lines[i].retracted - (leaves && on ? 0.8 : 0.)) < 0.0001);
                }
                CHECK(off == 5);
                CHECK(others >= 5);
            }
    }
    SECTION("the number of the wall decides on an overhang")
    {
        // The first layer of a plate on a thin pillar: all walls print in the air and have the same role.
        TriangleMesh mesh = make_cube(2., 2., 1.);
        mesh.merge(box(-4.f, -4.f, 1.f, 10.f, 10.f, 0.4f));
        for (const char *generator : {"classic", "arachne"}) {
            Items items(common);
            items["wall_generator"]                = generator;
            items["retract_after_outer_wall"]      = "1";
            items["detect_overhang_wall"]          = "1";
            items["extra_perimeters_on_overhangs"] = "0";
            const DynamicPrintConfig config = walls_config(items);
            Sliced                   sliced;
            slice(sliced, {mesh}, config);
            const std::vector<Printed> lines = lines_of(sliced.gcode(), config);
            size_t                  outer = 0, inner = 0;
            for (size_t i = 1; i < lines.size(); ++i)
                if (std::abs(lines[i - 1].z - 1.2) < 0.01 && std::abs(lines[i].z - 1.2) < 0.01 && lines[i].travel < 5. && lines[i].travel > 0.05) {
                    const bool leaves = lines[i - 1].length > 36.; // 4 x 10 mm, the inner walls are shorter
                    ++(leaves ? outer : inner);
                    CHECK(std::abs(lines[i].retracted - (leaves ? 0.8 : 0.)) < 0.0001);
                }
            CHECK(outer == 1);
            CHECK(inner >= 1);
        }
    }
    SECTION("no effect in spiral vase mode")
    {
        std::vector<std::string> moves;
        for (const char *on : {"0", "1"}) {
            const DynamicPrintConfig config = walls_config({{"spiral_mode", "1"}, {"wall_loops", "1"}, {"top_shell_layers", "0"}, {"retract_after_outer_wall", on}});
            Sliced                   sliced;
            slice(sliced, {make_cube(10., 10., 2.)}, config);
            std::string text = sliced.gcode(), kept;
            for (size_t pos = 0, end; pos < text.size(); pos = end + 1) {
                end = std::min(text.find('\n', pos), text.size());
                if (text[pos] != ';')
                    kept += text.substr(pos, end - pos) + "\n";
            }
            moves.emplace_back(std::move(kept));
        }
        CHECK(moves[0].size() > 1000);
        CHECK(moves[0] == moves[1]);
    }
}

TEST_CASE("Small support lines", "[walls]")
{
    // a table with a wide and a narrow side, so that there are long and short support lines
    TriangleMesh mesh = make_cube(4., 30., 5.);
    mesh.merge(box(0.f, 0.f, 5.f, 30.f, 30.f, 1.f));
    std::vector<std::vector<Printed>> all;
    for (const char *threshold : {"0", "2"}) {
        const DynamicPrintConfig config = walls_config({{"enable_support", "1"}, {"support_type", "tree(auto)"}, {"support_style", "organic"},
            {"support_speed", "40"}, {"support_interface_speed", "30"}, {"small_support_perimeter_speed", "50%"},
            {"small_support_perimeter_threshold", threshold}, {"slow_down_for_layer_cooling", "0"}, {"filament_max_volumetric_speed", "50"}});
        Sliced sliced;
        slice(sliced, {mesh}, config);
        all.emplace_back(lines_of(sliced.gcode(), config));
    }
    REQUIRE(all[0].size() == all[1].size());
    const double limit = 4. * PI;
    size_t       slower = 0, first_layer = 0;
    for (size_t i = 0; i < all[0].size(); ++i) {
        const Printed &off = all[0][i], &on = all[1][i];
        CHECK(off.points == on.points);
        const bool support = off.role == erSupportMaterial || off.role == erSupportMaterialInterface;
        if (std::abs(off.speed - on.speed) < 0.02)
            continue;
        CHECK(support);
        first_layer += off.z < 0.21;
        CHECK(off.length <= limit + 0.01);
        CHECK(std::abs(on.speed - 0.5 * off.speed) < 0.02);
        ++slower;
    }
    CHECK(slower > 10);
    CHECK(first_layer == 0);
}

TEST_CASE("Top surface expansion", "[walls]")
{
    // 40 x 30 x 1 mm with a knob of 8 mm in the middle, and beside it a covered plate 0.5 mm away
    TriangleMesh plate = make_cube(40., 30., 1.);
    plate.merge(box(16.f, 11.f, 1.f, 8.f, 8.f, 2.f));
    TriangleMesh covered = box(40.5f, 0.f, 0.f, 10.f, 30.f, 3.f);
    plate.merge(covered);
    // area found as top, in mm2: on the plate without the knob, under the knob, in the covered plate
    struct Areas { double open, knob, neighbour; };
    const auto areas = [&plate](const Items &items) {
        Items all{{"wall_loops", "2"}, {"only_one_wall_top", "0"}, {"top_shell_layers", "2"}, {"bottom_shell_layers", "2"}, {"sparse_infill_density", "15%"}};
        all.insert(items.begin(), items.end());
        Sliced sliced;
        slice(sliced, {plate}, walls_config(all));
        const PrintObject &object = *sliced.print.objects().front();
        const Layer       *layer  = object.get_layer(4);
        REQUIRE(std::abs(layer->print_z - 1.) < 0.001);
        ExPolygons tops;
        for (const LayerRegion *region : layer->regions())
            for (const Surface &surface : region->slices.surfaces) // fill_surfaces also hold the usual anchor under the knob, option or not
                if (surface.surface_type == stTop)
                    tops.emplace_back(surface.expolygon);
        const Point origin = get_extents(object.get_layer(0)->lslices).min;
        const auto  in     = [&tops, &origin](double x, double y, double dx, double dy) {
            Polygon area{Point::new_scale(x, y), Point::new_scale(x + dx, y), Point::new_scale(x + dx, y + dy), Point::new_scale(x, y + dy)};
            area.translate(origin);
            return Slic3r::area(intersection_ex(tops, ExPolygons{ExPolygon(area)})) * SCALING_FACTOR * SCALING_FACTOR;
        };
        const double knob = in(16., 11., 8., 8.);
        return Areas{in(0., 0., 40., 30.) - knob, knob, in(40.4, 0., 11., 30.)};
    };
    const Areas off     = areas({});
    const Areas on      = areas({{"top_surface_expansion", "5"}});
    const Areas half    = areas({{"top_surface_expansion", "2"}});
    const Areas inward  = areas({{"top_surface_expansion", "5"}, {"top_surface_expansion_direction", "inward"}});
    const Areas outward = areas({{"top_surface_expansion", "5"}, {"top_surface_expansion_direction", "outward"}});
    CHECK(off.open > 900.);
    CHECK(off.knob < 1.);
    CHECK(on.knob > 63.);      // 8 x 8 mm, closed
    CHECK(half.knob > 40.);    // a ring of 2 mm, 48 mm2
    CHECK(half.knob < 56.);
    CHECK(inward.knob > 63.);
    CHECK(outward.knob < 1.);  // nothing in the hole
    for (const Areas &a : {on, half, inward, outward}) {
        CHECK(a.open > off.open - 0.5);
        CHECK(a.neighbour < 0.1); // not over the gap
    }
}

TEST_CASE("Hidden wall after the seam", "[walls]")
{
    // two parts side by side: the seam belongs on the joint, with 10 mm of the joint after it
    const std::vector<TriangleMesh> parts{make_cube(20., 20., 4.), box(20.f, 0.f, 0.f, 20.f, 20.f, 4.f)};
    for (const char *generator : {"classic", "arachne"})
        for (const char *direction : {"ccw", "cw"})
            for (const char *position : {"aligned", "back"})
                for (const bool on : {false, true}) {
                    Sliced sliced;
                    slice(sliced, parts, walls_config({{"wall_generator", generator}, {"wall_direction", direction}, {"seam_position", position},
                                                       {"seam_embedded_headroom", on ? "10" : "0"}}));
                    SeamPlacer seams;
                    seams.init(sliced.print, [] {});
                    size_t hidden = 0, loops = 0;
                    for (const Layer *layer : sliced.print.objects().front()->layers()) {
                        const BoundingBox box = get_extents(layer->lslices);
                        const double      joint = 0.5 * unscale<double>(box.min.x() + box.max.x());
                        const double      low = unscale<double>(box.min.y()), high = unscale<double>(box.max.y());
                        for (const LayerRegion *region : layer->regions())
                            for (const ExtrusionEntity *entity : region->perimeters.flatten().entities) {
                                const auto *wall = dynamic_cast<const ExtrusionLoop *>(entity);
                                if (wall == nullptr || wall->role() != erExternalPerimeter)
                                    continue;
                                ExtrusionLoop loop(*wall);
                                float         overhang = 0.f;
                                seams.place_seam(layer, loop, Point(0, 0), overhang);
                                // how much of the joint prints after the seam?
                                double      length = 0.;
                                const Points points = loop.as_polyline().points;
                                for (size_t i = 0; i + 1 < points.size(); ++i) {
                                    const Vec2d  a = unscale(points[i]), b = unscale(points[i + 1]);
                                    const double from = (b - a).norm();
                                    if (std::abs(a.x() - joint) > 0.5 || std::abs(b.x() - joint) > 0.5)
                                        break;
                                    // only what lies more than 0.7 mm behind the outline counts
                                    const double stop = std::clamp(b.y(), low + 0.7, high - 0.7);
                                    length += from < EPSILON ? 0. : std::max(0., (stop - a.y()) * (b.y() > a.y() ? 1. : -1.));
                                    if (stop != b.y())
                                        break;
                                }
                                ++loops;
                                hidden += length > 8.4; // 10 mm less the tolerances
                            }
                    }
                    CHECK(loops == 40); // two parts, 20 layers
                    if (on)
                        CHECK(hidden == loops);
                    else
                        CHECK(hidden < loops);
                }
}
