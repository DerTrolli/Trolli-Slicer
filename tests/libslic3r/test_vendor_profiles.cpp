// Trolli Slicer: loading the presets of a maker (support interface speed in percent).
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/nowide/fstream.hpp>

#include "libslic3r/PresetBundle.hpp"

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
