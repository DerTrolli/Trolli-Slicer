// Trolli Slicer: loading the presets of a maker (support interface speed in percent, include), and which printers can mix colors.
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/nowide/fstream.hpp>

#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrinterMixing.hpp"
#include "libslic3r/TriangleMesh.hpp"

using namespace Slic3r;
namespace fs = boost::filesystem;

namespace {

// A maker with one printer model, written to a folder of its own that is removed at the end.
struct Maker
{
    struct Entry { std::string name, keys; bool usable; };

    std::vector<Entry> processes, machines;
    PresetBundle       bundle;
    fs::path           dir = fs::temp_directory_path() / fs::unique_path("trolli-maker-%%%%%%%%");

    ~Maker()
    {
        boost::system::error_code ignored;
        fs::remove_all(dir, ignored);
    }

    void write(const fs::path &file, const std::string &text) const
    {
        fs::create_directories(file.parent_path());
        boost::nowide::ofstream(file.string()) << text;
    }

    std::string write_list(const char *kind, const std::vector<Entry> &entries) const
    {
        std::string list;
        for (const Entry &entry : entries) {
            const std::string file = std::string(kind) + "/" + entry.name + ".json";
            write(dir / "Maker" / file, "{\"type\":\"" + std::string(kind) + "\",\"name\":\"" + entry.name + "\",\"instantiation\":\"" +
                                            (entry.usable ? "true" : "false") + "\"" + (entry.keys.empty() ? "" : ",") + entry.keys + "}");
            list += (list.empty() ? "" : ",") + ("{\"name\":\"" + entry.name + "\",\"sub_path\":\"" + file + "\"}");
        }
        return "[" + list + "]";
    }

    void load()
    {
        write(dir / "Maker" / "machine/Model.json", R"({"type":"machine_model","name":"Model","nozzle_diameter":"0.4","machine_tech":"FFF"})");
        write(dir / "Maker.json", R"({"name":"Maker","version":"01.00.00.00","machine_model_list":[{"name":"Model","sub_path":"machine/Model.json"}],"process_list":)" +
                                      write_list("process", processes) + ",\"machine_list\":" + write_list("machine", machines) + "}");
        bundle.load_vendor_configs_from_json(dir.string(), "Maker", PresetBundle::LoadSystem, ForwardCompatibilitySubstitutionRule::EnableSilent);
    }

    double interface_speed(const std::string &name)
    {
        const Preset *preset = bundle.prints.find_preset(name, false);
        return preset == nullptr ? -1. : preset->config.option<ConfigOptionFloats>("support_interface_speed")->values.front();
    }

    std::string gcode(const std::string &name, const std::string &key)
    {
        const Preset *preset = bundle.printers.find_preset(name, false);
        return preset == nullptr ? "no such printer" : preset->config.opt_string(key);
    }
};

} // namespace

TEST_CASE("Support interface speed in percent of the support speed", "[VendorProfiles]")
{
    Maker maker;
    maker.processes = {
        {"root", R"("support_speed":"100","support_interface_speed":"80")", false},
        {"percent", R"("inherits":"root","support_interface_speed":"60%")", false},
        {"same step", R"("inherits":"root","support_speed":"50","support_interface_speed":"60%")", true},
        {"speed of a child", R"("inherits":"percent","support_speed":"70")", true},
        {"number of a child", R"("inherits":"percent","support_speed":"70","support_interface_speed":"75")", true},
        {"child of a number", R"("inherits":"number of a child","support_speed":"60")", true},
        {"percent again", R"("inherits":"number of a child","support_interface_speed":"50%")", true},
        {"never faster", R"("inherits":"root","support_speed":"200","support_interface_speed":"100%")", true},
        {"child of a usable preset", R"("inherits":"same step")", true},
        {"no percent", R"("inherits":"root","support_speed":"30")", true},
        {"not a number", R"("inherits":"root","support_interface_speed":"x%")", true},
    };
    maker.load();
    CHECK(maker.interface_speed("same step") == 30.);
    CHECK(maker.interface_speed("speed of a child") == 42.);
    CHECK(maker.interface_speed("number of a child") == 75.);
    CHECK(maker.interface_speed("child of a number") == 75.);
    CHECK(maker.interface_speed("percent again") == 35.);
    CHECK(maker.interface_speed("never faster") == 80.);
    CHECK(maker.interface_speed("child of a usable preset") == 30.);
    CHECK(maker.interface_speed("no percent") == 80.);
    CHECK(maker.interface_speed("not a number") == 80.);
    CHECK_FALSE(maker.bundle.has_errors());
}

TEST_CASE("Presets that include others", "[VendorProfiles]")
{
    const std::string model = R"("printer_model":"Model","printer_variant":"0.4")";
    Maker maker;
    maker.machines = {
        {"root", R"("machine_start_gcode":"start root","machine_end_gcode":"end root","layer_change_gcode":"layer root")", false},
        {"start", R"("machine_start_gcode":"start template")", false},
        {"start and end", R"("machine_start_gcode":"start second","machine_end_gcode":"end second")", false},
        {"one", R"("inherits":"root","include":["start"],)" + model, true},
        {"bare name", R"("inherits":"root","include":"start",)" + model, true},
        {"two", R"("inherits":"root","include":["start and end","start"],)" + model, true},
        {"own on top", R"("inherits":"root","include":["start and end"],"machine_start_gcode":"start own",)" + model, true},
        {"child", R"("inherits":"one","machine_end_gcode":"end child")", true},
        {"none", R"("inherits":"root",)" + model, true},
    };
    maker.processes = {
        {"process root", R"("support_speed":"100","support_interface_speed":"80")", false},
        {"percent", R"("support_interface_speed":"50%")", false},
        {"included percent", R"("inherits":"process root","include":["percent"])", true},
        {"missing", R"("inherits":"process root","include":["nowhere"])", true},
    };
    maker.load();
    CHECK(maker.gcode("one", "machine_start_gcode") == "start template");
    CHECK(maker.gcode("one", "machine_end_gcode") == "end root");
    CHECK(maker.gcode("one", "layer_change_gcode") == "layer root");
    CHECK(maker.gcode("bare name", "machine_start_gcode") == "start template");
    CHECK(maker.gcode("two", "machine_start_gcode") == "start template");
    CHECK(maker.gcode("two", "machine_end_gcode") == "end second");
    CHECK(maker.gcode("own on top", "machine_start_gcode") == "start own");
    CHECK(maker.gcode("own on top", "machine_end_gcode") == "end second");
    CHECK(maker.gcode("child", "machine_start_gcode") == "start template");
    CHECK(maker.gcode("child", "machine_end_gcode") == "end child");
    CHECK(maker.gcode("none", "machine_start_gcode") == "start root");
    CHECK(maker.interface_speed("included percent") == 50.);
    // process and filament presets still load without the missing file, but it is reported
    CHECK(maker.interface_speed("missing") == 80.);
    CHECK(maker.bundle.has_errors());
}

TEST_CASE("A printer whose include is missing is left out", "[VendorProfiles]")
{
    const std::string model = R"("printer_model":"Model","printer_variant":"0.4")";
    Maker maker;
    maker.machines = {
        {"root", R"("machine_start_gcode":"start root")", false},
        {"broken", R"("inherits":"root","include":["nowhere"],)" + model, true},
        {"child of broken", R"("inherits":"broken","machine_end_gcode":"end")", true},
        {"good", R"("inherits":"root",)" + model, true},
    };
    maker.load(); // must not stop the other printers of this maker
    CHECK(maker.gcode("broken", "machine_start_gcode") == "no such printer");
    CHECK(maker.gcode("child of broken", "machine_start_gcode") == "no such printer");
    CHECK(maker.gcode("good", "machine_start_gcode") == "start root");
    CHECK(maker.bundle.has_errors());
}

TEST_CASE("Which printers can print mixed colors", "[VendorProfiles]")
{
    CHECK(mixing_ability(4, false, "", "Snapmaker U1") == MixingAbility::Tools);
    CHECK(mixing_ability(4, false, "M600", "Snapmaker U1") == MixingAbility::Tools);
    CHECK(mixing_ability(1, false, "M600", "Creality K1C") == MixingAbility::ByHand);
    CHECK(mixing_ability(1, false, "; pause\n  m600 ; change\nG1 E1", "") == MixingAbility::ByHand);
    CHECK(mixing_ability(1, false, "M400\nM600 B10 X115", "") == MixingAbility::ByHand);
    CHECK(mixing_ability(1, false, "{if layer_num > 0}PAUSE{endif}", "") == MixingAbility::ByHand);
    CHECK(mixing_ability(1, true, "", "") == MixingAbility::ByHand);
    CHECK(mixing_ability(1, false, "", "") == MixingAbility::Unknown);
    CHECK(mixing_ability(1, false, "; M600\n\n;PAUSE", "") == MixingAbility::Unknown);
    CHECK(mixing_ability(1, false, "M620 S[next_extruder]A\nM106 P1 S0\nM400\nT[next_extruder]", "Bambu Lab X1 Carbon") == MixingAbility::Changer);
    CHECK(mixing_ability(1, false, "M6000\nM1007 S0", "") == MixingAbility::Changer);
    CHECK(mixing_ability(2, false, "", "RatRig V-Core 4 IDEX 300 COPY MODE") == MixingAbility::No);
    CHECK(mixing_ability(2, false, "", "EXO42 IDRE\nEXO42 IDRE Mirror Mode (0.4 nozzle)") == MixingAbility::No);
    CHECK(can_mix_colors(MixingAbility::Tools));
    CHECK(can_mix_colors(MixingAbility::Unknown));
    CHECK_FALSE(can_mix_colors(MixingAbility::ByHand));
    CHECK_FALSE(can_mix_colors(MixingAbility::No));
}

namespace {

// A cube on a printer with two nozzles and one mix (filament 3), only applied and checked, not sliced.
struct CheckedPlate
{
    DynamicPrintConfig    config = DynamicPrintConfig::full_print_config();
    StringObjectException error, warning;

    CheckedPlate()
    {
        config.set_num_extruders(2);
        config.set_num_filaments(2);
        const std::vector<std::string> colors = {"#FF0000", "#00FF00"};
        config.option<ConfigOptionStrings>("filament_colour")->values = colors;
        config.option<ConfigOptionFloats>("filament_diameter")->values = {1.75, 1.75};
        MixedFilamentManager mixes;
        mixes.add_custom_filament(1, 2, 50, colors);
        config.set("mixed_filament_definitions", mixes.serialize_custom_entries());
        config.set("enable_prime_tower", false);
        config.set("use_relative_e_distances", false);
        config.set_key_value("default_acceleration", new ConfigOptionFloats{0.}); // otherwise the warning about the acceleration comes first
    }

    void check(int filament)
    {
        Model        model;
        ModelObject *object = model.add_object();
        object->add_volume(make_cube(10., 10., 2.));
        object->add_instance()->set_offset(Vec3d(50., 50., 0.));
        object->config.set("extruder", filament);
        Print print;
        print.set_status_silent();
        print.apply(model, config);
        CHECK(print.mixed_filament_manager().is_mixed(3, 2));
        warning = {};
        error   = print.validate(&warning);
    }
};

} // namespace

TEST_CASE("Warning about mixed colors in copy and mirror mode", "[VendorProfiles]")
{
    const std::string text = "both heads of this printer print the same";
    CheckedPlate      plate;
    // as in the presets of Volumic: the model does not name the mode, only the preset does
    plate.config.set("printer_model", "EXO42 IDRE");
    plate.config.set_key_value("printer_settings_id", new ConfigOptionString("EXO42 IDRE COPY MODE (0.4 nozzle)"));
    plate.check(3);
    CHECK(plate.error.string == "");
    CHECK(plate.warning.string.find(text) != std::string::npos);
    plate.check(1); // no mix on the plate
    CHECK(plate.error.string == "");
    CHECK(plate.warning.string.find(text) == std::string::npos);
    plate.config.set_key_value("printer_settings_id", new ConfigOptionString("EXO42 IDRE (0.4 nozzle)"));
    plate.check(3);
    CHECK(plate.error.string == "");
    CHECK(plate.warning.string.find(text) == std::string::npos);
    plate.config.set("printer_model", "EXO42 IDRE MIRROR MODE");
    plate.check(3);
    CHECK(plate.warning.string.find(text) != std::string::npos);
}

TEST_CASE("Limits of settings with decimals are checked before slicing", "[VendorProfiles]")
{
    const auto error_at = [](const char *on, const char *key, double value) {
        CheckedPlate plate;
        if (on)
            plate.config.set(on, true);
        plate.config.set(key, value);
        plate.check(1);
        return plate.error.opt_key;
    };
    for (const double wrong : {0., 0.005, 0.25, 1.})
        CHECK(error_at("zaa_enabled", "zaa_min_z", wrong) == "zaa_min_z");
    for (const double right : {0.01, 0.05, 0.2})
        CHECK(error_at("zaa_enabled", "zaa_min_z", right) == "");
    CHECK(error_at(nullptr, "zaa_min_z", 1.) == "");
    for (const double wrong : {0., 0.7, 1.4, 2.})
        CHECK(error_at("brick_layers", "brick_layers_flow_ratio", wrong) == "brick_layers_flow_ratio");
    for (const double right : {0.8, 1., 1.3})
        CHECK(error_at("brick_layers", "brick_layers_flow_ratio", right) == "");
    CHECK(error_at(nullptr, "brick_layers_flow_ratio", 2.) == "");
}
