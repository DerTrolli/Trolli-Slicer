#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>
#include <sstream>

#include "libslic3r/GCode.hpp"
#include "libslic3r/Print.hpp"

using namespace Slic3r;

TEST_CASE("Tower skips must not suppress required object tool changes", "[WipeTower][LocalZ][GCode]")
{
    auto dynamic_config = DynamicPrintConfig::full_print_config();
    dynamic_config.set_num_extruders(3);
    dynamic_config.set_num_filaments(3);
    dynamic_config.set("enable_prime_tower", true);
    dynamic_config.set("wipe_tower_no_sparse_layers", true);
    dynamic_config.option<ConfigOptionFloats>("flush_volumes_matrix")->values.assign(9, 100.);
    PrintConfig config;
    config.apply(dynamic_config, true);

    const std::vector<WipeTower::ToolChangeResult>              priming;
    std::vector<std::vector<WipeTower::ToolChangeResult>>       nominal;
    const std::vector<std::vector<WipeTower::ToolChangeResult>> local_z;
    const std::vector<std::vector<WipeTower::box_coordinates>>  reserves;
    const WipeTower::ToolChangeResult                           final_purge{};
    SECTION("Above the last planned tower layer") {}
    SECTION("Sparse tower layers without a planned tool change")
    {
        WipeTower::ToolChangeResult sparse{};
        sparse.initial_tool = sparse.new_tool = 0;
        sparse.layer_height                   = .2f;
        nominal                               = {{sparse}, {sparse}};
    }
    WipeTowerIntegration tower(config, 0, Vec3d::Zero(), priming, nominal, local_z, reserves, final_purge, 0.f, BoundingBoxf{});
    tower.next_layer();
    tower.next_layer();
    tower.set_is_first_print(false);
    GCode generator;
    generator.apply_print_config(config);
    generator.writer().set_extruders({0, 1, 2});
    generator.writer().set_extruder(2); // The previous pass left a different filament active.
    generator.writer().set_position(Vec3d(100., 100., 23.05));

    CHECK(tower.is_empty_wipe_tower_gcode(generator, 2, false));
    REQUIRE_FALSE(tower.is_empty_wipe_tower_gcode(generator, 0, false));
    // Once the requested filament is active, the same omitted tower layer
    // must not request another switch or emit extra G-code.
    generator.writer().set_extruder(0);
    CHECK(tower.is_empty_wipe_tower_gcode(generator, 0, false));
    CHECK(tower.tool_change(generator, 0, false).empty());
}

// Trolli Slicer
TEST_CASE("A tower without sparse layers has one height rule for all its lines", "[WipeTower][LocalZ][GCode]")
{
    auto dynamic_config = DynamicPrintConfig::full_print_config();
    dynamic_config.set_num_extruders(2);
    dynamic_config.set_num_filaments(2);
    dynamic_config.set("enable_prime_tower", true);
    dynamic_config.set("wipe_tower_no_sparse_layers", true);
    PrintConfig config;
    config.apply(dynamic_config, true);

    const auto result = [](size_t from, size_t to, float height) {
        WipeTower::ToolChangeResult out{};
        out.initial_tool = from;
        out.new_tool     = to;
        out.layer_height = height;
        return out;
    };
    const std::vector<WipeTower::ToolChangeResult>             priming;
    const std::vector<std::vector<WipeTower::box_coordinates>> reserves;
    const WipeTower::ToolChangeResult                          final_purge{};
    // no change, no change, only a change for a gradient pass, no change, a change, no change
    const std::vector<std::vector<WipeTower::ToolChangeResult>> nominal{{result(0, 0, .25f)}, {result(0, 0, .2f)}, {result(1, 1, .2f)},
                                                                        {result(1, 1, .2f)},  {result(1, 0, .1f)}, {result(0, 0, .2f)}};
    const std::vector<std::vector<WipeTower::ToolChangeResult>> local_z{{}, {}, {result(0, 1, .2f)}, {}, {}, {}};
    WipeTowerIntegration tower(config, 0, Vec3d::Zero(), priming, nominal, local_z, reserves, final_purge, 0.f, BoundingBoxf{});
    tower.set_is_first_print(false);

    const bool   sparse[] = {false, true, false, true, false, true};
    const double height[] = {.25, .25, .45, .45, .55, .55};
    for (size_t layer = 0; layer < nominal.size(); ++layer) {
        CHECK(tower.tower_layer_is_sparse(layer) == sparse[layer]);
        CHECK(std::abs(tower.compacted_tower_z(layer, 0.) - height[layer]) < 1e-5);
        CHECK(std::abs(tower.compacted_tower_z(layer, .1) - height[layer] - .1) < 1e-5);
    }

    // The question "is there something to print" follows the same rule. The first layer is printed also without a change.
    GCode generator;
    generator.apply_print_config(config);
    generator.writer().set_extruders({0, 1});
    generator.writer().set_extruder(0);
    generator.writer().set_position(Vec3d(100., 100., 1.));
    for (size_t layer = 0; layer < nominal.size(); ++layer) {
        tower.next_layer();
        CHECK(tower.is_empty_wipe_tower_gcode(generator, 0, true) == sparse[layer]);
    }
}

// Trolli Slicer
namespace Slic3r {
struct GCodeWipeTowerTestAccess
{
    // What the export of a print does before its first layer.
    static void prepare(GCode &gcode, double nominal_z)
    {
        gcode.m_placeholder_parser_integration.init(gcode.m_writer);
        gcode.m_nominal_z = nominal_z;
    }
};
} // namespace Slic3r

TEST_CASE("The nozzle stays pulled back until it is down on a low tower", "[WipeTower][GCode]")
{
    auto dynamic_config = DynamicPrintConfig::full_print_config();
    dynamic_config.set("enable_prime_tower", true);
    dynamic_config.set("wipe_tower_no_sparse_layers", true);
    dynamic_config.option<ConfigOptionEnumsGeneric>("z_hop_types")->values.assign(1, int(ZHopType::zhtNormal)); // the automatic lift asks for the overhangs of a print
    PrintConfig config;
    config.apply(dynamic_config, true);

    WipeTower::ToolChangeResult finish{}; // the layer is only finished, no tool change
    finish.layer_height    = .25f;
    finish.is_finish_first = true;
    const std::vector<WipeTower::ToolChangeResult>              priming;
    const std::vector<std::vector<WipeTower::ToolChangeResult>> nominal{{finish}};
    const std::vector<std::vector<WipeTower::ToolChangeResult>> local_z;
    const std::vector<std::vector<WipeTower::box_coordinates>>  reserves;
    const WipeTower::ToolChangeResult                           final_purge{};
    WipeTowerIntegration tower(config, 0, Vec3d::Zero(), priming, nominal, local_z, reserves, final_purge, 0.f, BoundingBoxf{});
    tower.set_is_first_print(false);
    tower.next_layer();
    GCode generator;
    generator.apply_print_config(config);
    generator.writer().set_extruders({0});
    generator.writer().set_extruder(0);
    generator.writer().set_position(Vec3d(100., 100., 6.));
    GCodeWipeTowerTestAccess::prepare(generator, 6.);

    std::istringstream gcode(tower.tool_change(generator, 0, true).to_string());
    double z = 6.;
    int    pushes = 0;
    for (std::string line; std::getline(gcode, line);) {
        line = line.substr(0, line.find(';'));
        if (const size_t pos = line.find(" Z"); pos != std::string::npos)
            z = std::atof(line.c_str() + pos + 2);
        if (const size_t pos = line.find(" E"); pos != std::string::npos && std::atof(line.c_str() + pos + 2) > 0.) {
            ++pushes;
            CHECK(std::abs(z - .25) < 1e-5);
        }
    }
    CHECK(pushes == 1);
    CHECK(std::abs(z - 6.) < 1e-5); // back at the height of the print
}
