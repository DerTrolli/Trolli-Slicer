#include "TextureFilaments.hpp"

#include <algorithm>

#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/PresetBundle.hpp"

#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/Plater.hpp"

namespace Slic3r::GUI::TextureFilaments {

static std::vector<std::string> physical_hex()
{
    const PresetBundle *bundle = wxGetApp().preset_bundle;
    if (bundle == nullptr)
        return {};
    const auto *colors = bundle->project_config.option<ConfigOptionStrings>("filament_colour");
    return colors == nullptr ? std::vector<std::string>() : colors->values;
}

std::vector<ColorRGBA> physical_colors()
{
    std::vector<ColorRGBA> out;
    for (const std::string &hex : physical_hex()) {
        ColorRGBA color = ColorRGBA::GRAY();
        decode_color(hex, color);
        out.push_back(color);
    }
    return out;
}

int free_slots()
{
    const PresetBundle *bundle = wxGetApp().preset_bundle;
    if (bundle == nullptr)
        return 0;
    return std::max(0, int(MAXIMUM_FILAMENT_NUMBER) - int(bundle->mixed_filaments.total_filaments(physical_hex().size())));
}

// A mix of two filaments in a fixed ratio. A gradient or a pattern is not one, even if its numbers are the same.
static bool is_plain_mix(const MixedFilament &mix)
{
    return !mix.gradient_enabled && mix.manual_pattern.empty() && !MixedFilamentManager::is_ladder_row(mix) &&
           mix.distribution_mode == int(MixedFilament::Simple) && mix.component_a_surface_offset == 0.f && mix.component_b_surface_offset == 0.f;
}

std::vector<std::string> mixes_signature()
{
    std::vector<std::string> out;
    if (const PresetBundle *bundle = wxGetApp().preset_bundle; bundle != nullptr)
        for (const MixedFilament &mix : bundle->mixed_filaments.mixed_filaments())
            if (mix.enabled && !mix.deleted)
                out.push_back(std::to_string(mix.component_a) + '/' + std::to_string(mix.component_b) + '/' + std::to_string(mix.mix_b_percent) +
                              (is_plain_mix(mix) ? "" : "/other"));
    return out;
}

std::string mix_color(const std::string &hex_a, const std::string &hex_b, int percent_a)
{
    return MixedFilamentManager::blend_color(hex_a, hex_b, percent_a, 100 - percent_a);
}

int find_mix(int filament_a, int filament_b, int percent_a)
{
    const PresetBundle *bundle = wxGetApp().preset_bundle;
    if (bundle == nullptr)
        return -1;
    int id = int(physical_hex().size());
    for (const MixedFilament &mix : bundle->mixed_filaments.mixed_filaments()) {
        if (!mix.enabled || mix.deleted)
            continue; // has no number
        const int a = int(mix.component_a) - 1, b = int(mix.component_b) - 1;
        if (is_plain_mix(mix) && ((a == filament_a && b == filament_b && mix.mix_b_percent == 100 - percent_a) ||
                                  (a == filament_b && b == filament_a && mix.mix_b_percent == percent_a)))
            return id;
        ++id;
    }
    return -1;
}

int ensure_mix(int filament_a, int filament_b, int percent_a)
{
    if (const int id = find_mix(filament_a, filament_b, percent_a); id >= 0)
        return id;
    const std::vector<std::string> colors = physical_hex();
    const int                      count  = int(colors.size());
    if (filament_a < 0 || filament_b < 0 || filament_a >= count || filament_b >= count || filament_a == filament_b || free_slots() == 0)
        return -1;
    Plater *plater = wxGetApp().plater();
    if (plater == nullptr || !plater->resolve_z_shift_conflict(Plater::ZShiftTrigger::AddMix))
        return -1;

    PresetBundle         &bundle = *wxGetApp().preset_bundle;
    MixedFilamentManager &mixes  = bundle.mixed_filaments;
    mixes.add_custom_filament(unsigned(filament_a + 1), unsigned(filament_b + 1), 100 - percent_a, colors);
    // The list is read back from here when the panel is updated.
    if (auto *saved = bundle.project_config.option<ConfigOptionString>("mixed_filament_definitions"))
        saved->value = mixes.serialize_custom_entries();
    plater->sidebar().update_mixed_filament_panel(false);
    return find_mix(filament_a, filament_b, percent_a);
}

} // namespace Slic3r::GUI::TextureFilaments
