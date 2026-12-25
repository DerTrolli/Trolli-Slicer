// Trolli Slicer: writes every setting of every preset as the program sees it after loading, one text file per maker.
//   trolli_preset_dump <profiles folder> <output folder>
// Compare two folders with trolli/tools/profilecheck/presetdiff.py to see what a change to loader or profiles does.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/nowide/fstream.hpp>

#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/Utils.hpp"

using namespace Slic3r;
namespace fs = boost::filesystem;

static std::string one_line(const std::string &text)
{
    std::string out;
    for (const char c : text)
        out += c == '\n' ? std::string("\\n") : c == '\t' ? std::string("\\t") : std::string(1, c);
    return out;
}

static size_t dump(const char *kind, const PresetCollection &presets, std::ostream &out)
{
    size_t count = 0;
    for (const Preset &preset : presets.get_presets()) {
        if (!preset.is_system)
            continue;
        ++count;
        const std::string head = std::string(kind) + "\t" + preset.name + "\t";
        out << head << "(alias)\t" << preset.alias << "\n" << head << "(setting_id)\t" << preset.setting_id << "\n"
            << head << "(filament_id)\t" << preset.filament_id << "\n";
        for (const std::string &old : preset.renamed_from)
            out << head << "(renamed_from)\t" << old << "\n";
        for (const std::string &key : preset.config.keys())
            out << head << key << "\t" << one_line(preset.config.opt_serialize(key)) << "\n";
    }
    return count;
}

int main(int argc, char **argv)
{
    if (argc != 3 || !fs::is_directory(argv[1])) {
        std::printf("usage: trolli_preset_dump <profiles folder> <output folder>\n");
        return 2;
    }
    set_logging_level(1);
    fs::create_directories(argv[2]);
    set_data_dir(argv[2]); // only a name for the program, nothing is read from there

    const std::string        library = "OrcaFilamentLibrary"; // first, others inherit from it
    std::vector<std::string> vendors;
    for (const fs::directory_entry &entry : fs::directory_iterator(argv[1]))
        if (entry.path().extension() == ".json" && fs::is_directory(fs::path(argv[1]) / entry.path().stem()))
            vendors.emplace_back(entry.path().stem().string());
    std::sort(vendors.begin(), vendors.end(), [&library](const std::string &a, const std::string &b) {
        return a != b && (a == library || (b != library && a < b));
    });

    int          failed = 0;
    PresetBundle base;
    for (const std::string &vendor : vendors) {
        PresetBundle  own;
        PresetBundle &bundle = vendor == library ? base : own;
        std::string   error;
        try {
            bundle.load_vendor_configs_from_json(argv[1], vendor, PresetBundle::LoadSystem, ForwardCompatibilitySubstitutionRule::EnableSilent,
                                                 vendor == library ? nullptr : &base);
        } catch (const std::exception &ex) {
            error = one_line(ex.what());
            ++failed;
        }
        boost::nowide::ofstream out((fs::path(argv[2]) / (vendor + ".txt")).string());
        if (!error.empty())
            out << "vendor\t" << vendor << "\t(failed)\t" << error << "\n";
        const size_t prints = dump("process", bundle.prints, out), filaments = dump("filament", bundle.filaments, out),
                     printers = dump("machine", bundle.printers, out);
        std::printf("%s: %zu printers, %zu processes, %zu filaments%s%s\n", vendor.c_str(), printers, prints, filaments,
                    bundle.has_errors() ? ", reports errors " : "", error.c_str());
    }
    std::printf("%zu makers, %d could not be loaded\n", vendors.size(), failed);
    return failed == 0 ? 0 : 1;
}
