#pragma once

#include "PrintConfig.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace Slic3r {

/// Feature-filament option keys that can be overridden at object or volume level.
inline const std::vector<std::string> &mixed_filament_feature_keys()
{
    static const std::vector<std::string> keys = {
        "wall_filament",
        "sparse_infill_filament",
        "solid_infill_filament",
        "color_core_filament",
        "support_filament",
        "support_interface_filament",
    };
    return keys;
}

/// Map a 1-based filament ID through a deletion remap table.
///
/// The table is indexed by the old 1-based ID and contains the new 1-based ID.
/// Zero means that the old filament no longer exists and the caller should use
/// its default behavior. `total_filaments` is a defensive upper bound.
inline unsigned int remap_filament_config_id(int old_id,
                                             const std::vector<unsigned int> &id_remap,
                                             size_t total_filaments)
{
    if (old_id <= 0 || static_cast<size_t>(old_id) >= id_remap.size())
        return 0;

    const unsigned int mapped_id = id_remap[static_cast<size_t>(old_id)];
    return static_cast<size_t>(mapped_id) > total_filaments ? 0 : mapped_id;
}

/// Trolli Slicer: the body inside (see ColorCore.hpp) needs a real filament. Without one it is switched off here, or it would
/// silently get the one from the process settings. Returns true if that happened to a body that was on.
template<class ConfigLike>
inline bool set_body_filament(ConfigLike &config, unsigned int new_id, size_t num_physical)
{
    if (new_id >= 1 && size_t(new_id) <= num_physical) {
        config.set_key_value("color_core_filament", new ConfigOptionInt(int(new_id)));
        return false;
    }
    const ConfigOption *on = config.option("color_core");
    const bool was_on = on != nullptr && on->getBool();
    config.erase("color_core_filament");
    config.set_key_value("color_core", new ConfigOptionBool(false));
    return was_on;
}

/// Remap object/volume config-level filament references after a deletion.
/// Returns true if a body inside had to be switched off.
///
/// `extruder` uses explicit zero for the default filament, matching the existing
/// mixed-filament cleanup convention. Feature-filament overrides are erased when
/// their old filament is gone so the corresponding global default takes effect.
inline bool remap_model_config_filament_ids(ModelConfig &config,
                                             const std::vector<unsigned int> &id_remap,
                                             size_t total_filaments,
                                             size_t num_physical = size_t(-1))
{
    bool body_gone = false;
    if (config.has("extruder")) {
        const int old_id = config.extruder();
        const unsigned int mapped_id = remap_filament_config_id(old_id, id_remap, total_filaments);
        if (mapped_id == 0) {
            if (old_id > 0)
                config.set("extruder", 0);
        } else {
            config.set("extruder", static_cast<int>(mapped_id));
        }
    }

    for (const std::string &key : mixed_filament_feature_keys()) {
        if (!config.has(key))
            continue;

        const int old_id = config.opt_int(key);
        const unsigned int mapped_id = remap_filament_config_id(old_id, id_remap, total_filaments);
        if (key == "color_core_filament") {
            if (old_id > 0)
                body_gone |= set_body_filament(config, mapped_id, num_physical);
        } else if (mapped_id == 0) {
            if (old_id > 0)
                config.erase(key);
        } else {
            config.set(key, static_cast<int>(mapped_id));
        }
    }
    return body_gone;
}

/// Remap feature-filament keys in a global DynamicPrintConfig after a deletion.
inline void remap_dynamic_config_feature_filament_ids(DynamicPrintConfig &config,
                                                       const std::vector<unsigned int> &id_remap,
                                                       size_t total_filaments)
{
    for (const std::string &key : mixed_filament_feature_keys()) {
        if (!config.has(key))
            continue;

        const int old_id = config.opt_int(key);
        const unsigned int mapped_id = remap_filament_config_id(old_id, id_remap, total_filaments);
        if (mapped_id == 0) {
            if (old_id > 0)
                config.erase(key);
        } else {
            config.set(key, static_cast<int>(mapped_id));
        }
    }
}

} // namespace Slic3r
