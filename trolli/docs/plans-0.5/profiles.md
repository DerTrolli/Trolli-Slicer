<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Work package "profiles": other printers and presets

Base: worktree `step5`, HEAD 37c6f806b7. References: OrcaSlicer v2.5.4 (tree 74449c731fb5), BambuStudio v02.09.02.65, PrusaSlicer version_2.9.4 (code) and version_2.7.4 (its bundled AGPL profiles).

Status words: **read** = seen in source or data. **computed** = calculated from the JSON files. **assumed** = not proven.
Nothing here has been compiled, sliced or printed. All C++ below is a proposal.

The U1 is not affected by the data and loader parts. Its presets (`submodules/Profiles/Snapmaker`, read on the build server) contain no percent value in the seven affected keys and no `include`.

## 0. What to do tonight, in this order

| # | Part | Changes G-code of | Risk |
|---|---|---|---|
| A | Heating: Flashforge AD5M/AD5X, Dremel 3D45, Folgertech; two typing faults | only these printers | low |
| B | First layer 20 mm/s for 25 presets with a source | only these presets | low |
| C | Support interface speed in percent (loader) | 266 presets, always slower | medium |
| D | `include` in presets (loader) | nothing today | low |
| E | "Not tested" note, lock colour mixing where filament is changed by hand | nothing (window only, plus one warning) | medium (window layout) |
| F | Checker corrected | tool only | low |
| G | Weekly read-only watcher | tool only | low |

Not tonight: refreshing whole vendors, new Bambu profiles, printers with nozzle grouping (sections 3, 4).
Make A to D separate commits, so that each can be taken back alone.

No new print settings are needed. A to C are repairs of faults, D has no effect yet, E is display.

## 1. Speeds in percent

### 1.1 The premise in the task is wrong
Upstream OrcaSlicer does **not** resolve these percents. Read in v2.5.4 (`src/libslic3r/PrintConfig.cpp`, about line 9830) and main (about 11096): the code is the same as ours at `PrintConfig.cpp:7844-7853`:

```cpp
} else if ((opt_key == "initial_layer_print_height" || opt_key == "initial_layer_speed" || opt_key == "internal_solid_infill_speed" ||
            opt_key == "top_surface_speed" || opt_key == "support_interface_speed" || opt_key == "outer_wall_speed" ||
            opt_key == "support_object_xy_distance") && value.find("%") != std::string::npos) {
    //BBS: this is old profile in which value is expressed as percentage. But now these key-value must be absolute value.
    //Reset to default value by erasing these key to avoid parsing error.
    opt_key = "";
```
All 62 sampled upstream preset files (v2.5.4) still hold the same percents. So there is no proven loader to port; part C is our own code, on PrusaSlicer's documented meaning.
Source: https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/v2.5.4/src/libslic3r/PrintConfig.cpp

### 1.2 What really happens (computed, 1134 entries)
- **Seven keys erased**: the value of the parent is used.
- **All other keys**: the "%" is dropped and the bare number used (`"35%"` becomes 35 mm/s), because `ConfigOptionFloats::deserialize` reads a number and stops. The checker text ("uses the value of the parent") is wrong for these.

Meaning of the percents, from PrusaSlicer, where these presets come from
(https://raw.githubusercontent.com/prusa3d/PrusaSlicer/version_2.9.4/src/libslic3r/PrintConfig.cpp):
support interface speed = % of support speed (3415-3424); xy distance = % of external wall width (3251-3262); solid infill = % of infill (3066); top = % of solid infill (3677); first layer speed = % scales the default speeds, no single base (1660); first layer infill = % of solid infill (1671).

### 1.3 Decision per key

| Key | Presets | Decision | Reason |
|---|---|---|---|
| support_interface_speed | 345 entries | loader, part C | exact base is documented |
| initial_layer_speed | 142 entries | numbers in 25 files, part B | formula has no single base; "35% of 25" would give 8.75 |
| support_object_xy_distance | 372 entries | leave | BBS made it absolute on purpose ("Support with too small spacing may touch the object and difficult to remove"); resolving gives 0.2 to 0.27 mm instead of 0.35 to 0.5 |
| internal_solid_infill / top "100%" (RatRig) | few | leave | would double the speed to 400-500; nobody has tested that |
| initial_layer_infill_speed | 143 entries | leave | read as 20 to 50 mm/s, sensible for a first layer |
| bridge, ironing, fan percent as numbers | few | leave | upstream identical, values plausible |

Rule used throughout: **without a test print, a repair may make a foreign printer slower, never faster.** The percents were never honoured by any Orca version, so everyone who printed with these presets used today's values.

### 1.4 Part B: first layer 20 mm/s
Fault: the child says 35 to 50 percent, the program silently takes 45 mm/s from `fdm_process_common.json:95`. `initial_layer_speed` is used for everything on the first layer except the bottom surface (`GCode.cpp` about 8738).

Set `"initial_layer_speed": "20"` (keep `initial_layer_infill_speed` as it is) in:

- `resources/profiles/Anycubic/process/` (6): `0.15mm Optimal`, `0.20mm Standard`, `0.30mm Draft` for `@Anycubic 4MaxPro2` and `@Anycubic i3MegaS`
- `resources/profiles/Artillery/process/` (9): X1 (0.16 Optimal, 0.20 Standard, 0.24 Draft), Hornet (same three), Genius (0.15 Optimal, 0.20 Standard, 0.25 Draft)
- `resources/profiles/FLSun/process/` (10): Q5 and QQSPro (0.08 Fine, 0.16 Optimal, 0.20 Standard, 0.24 Draft, 0.30 Extra Draft)

Sources (read, HTTP 200):
- https://raw.githubusercontent.com/prusa3d/PrusaSlicer/version_2.7.4/resources/profiles/Anycubic.ini : `*common_4max*` and `*common_mega*`: 20
- https://raw.githubusercontent.com/prusa3d/PrusaSlicer/version_2.7.4/resources/profiles/Artillery.ini : `*common*`: 20 (one "SLOW" preset 15)
- https://raw.githubusercontent.com/prusa3d/PrusaSlicer/version_2.7.4/resources/profiles/FLSun.ini : `*common_flsunq*`: 20
- Second source, Cura: `artillery_base`, `anycubic_4max`, `anycubic_i3_mega_s` have `speed_layer_0` 20 (https://raw.githubusercontent.com/Ultimaker/Cura/main/resources/definitions/artillery_base.def.json and the two others). LGPL-3.0, used as evidence only.

These are the profiles of PrusaSlicer/Cura, not documents of the makers. FLSun differs inside its own source: SPEED 35, DETAIL 40 %, 0.24/0.30 20 %. We take the common value 20 for all five.

**Left at 45, no source found**: Anycubic Chiron, Kobra Max, Kobra Plus; Kobra 2 ("50%" of 150 would be 75, faster than now); Artillery X2, Genius Pro; FLSun SR. Cura has definitions for Chiron, Kobra Max/Plus and SR, but without a first layer speed, so its general default 30 applies. That is no statement about these printers. Two web searches gave only forum values. Question for the owner, section 9.
Creality 15, Comgrow/Sovol/Lulzbot/Voxelab/UltiMaker 20 and Raise3D 15 already are slow through their parent: leave.

Raise `"version"` by one in each manifest whose files change, otherwise an installed copy in the settings folder is not replaced (earlier Vyper commits did the same): `Anycubic.json` 02.03.01.14 to .15; `Artillery.json`, `FLSun.json`, `Flashforge.json`, `Folgertech.json`, `Dremel.json` 02.03.01.10 to .11.

### 1.5 Part C: support interface speed in the loader
Files: `src/libslic3r/Preset.hpp` (macro beside the JSON keys, 39-70), `src/libslic3r/Config.cpp` (`load_from_json`, 832 ff.), `src/libslic3r/PresetBundle.cpp` (`parse_subfile`, 3459 ff.).

Why a loader: vendor files stay identical to upstream, and refreshed files work without another edit. `handle_legacy` stays untouched, so projects and user presets behave as before.

Trap found while computing: 52 Prusa XL presets get the percent from one ancestor and `support_speed` from a later child. Resolving at each step gives 42 mm/s; PrusaSlicer resolves at the end (52.5 or 56.25). So **carry the percent along the chain and resolve it once at the usable preset.**

1. `Preset.hpp`: `#define TROLLI_JSON_KEY_INTERFACE_PERCENT "support_interface_speed_percent"`
2. `Config.cpp`, before the final `else` of the key chain (after `ORCA_JSON_KEY_RENAMED_FROM`, about 890):
```cpp
} else if (!load_inherits_to_config && it.key() == "support_interface_speed" && it.value().is_string() &&
           boost::ends_with(it.value().get<std::string>(), "%")) {
    // Trolli Slicer: percent of the support speed (PrusaSlicer: ratio_over support_material_speed), see parse_subfile.
    key_values.emplace(TROLLI_JSON_KEY_INTERFACE_PERCENT, it.value().get<std::string>());
```
   `load_inherits_to_config` is false only for the vendor loader (`PresetBundle.cpp:3486`); every other caller uses the wrapper that passes true (read). No file holds this key as an array (computed).
3. `parse_subfile`: declare before the lambda `std::map<std::string, double> interface_percent;` and capture it by reference (`&interface_percent`). It must live for the whole vendor. Preset names are unique inside the process list, and only `TYPE_PRINT` uses it.
   Directly after `config.apply(config_src);` and before the `instantiation == "false"` return:
```cpp
if (presets_collection->type() == Preset::TYPE_PRINT) {
    double percent = 0.;
    if (auto own = key_values.find(TROLLI_JSON_KEY_INTERFACE_PERCENT); own != key_values.end())
        percent = std::atof(own->second.c_str());
    else if (!config_src.has("support_interface_speed"))
        if (auto parent = interface_percent.find(inherits); parent != interface_percent.end())
            percent = parent->second;
    if (percent > 0.)
        interface_percent[preset_name] = percent;
}
```
   After the `instantiation == "false"` block and before `Preset::normalize(config)`:
```cpp
if (auto it = interface_percent.find(preset_name); presets_collection->type() == Preset::TYPE_PRINT && it != interface_percent.end()) {
    // Never faster than before: no Orca version has ever used the percent, so faster values are untested.
    auto       *own  = config.option<ConfigOptionFloats>("support_interface_speed");
    const auto *base = config.option<ConfigOptionFloats>("support_speed");
    if (own && base && !base->values.empty())
        for (size_t i = 0; i < own->values.size(); ++i)
            if (const double support = base->get_at(i); support > 0.)
                own->values[i] = std::min(own->values[i], support * it->second / 100.);
}
```
   Both options are `coFloats` in this tree (`PrintConfig.cpp:5759`, 5830; read).
   A usable preset can be a parent too (3695 stores the resolved value). This happens four times (computed): the Lulzbot "0.18mm High Detail" presets inherit from the changed "0.25mm Standard" ones and set neither speed, so the result is the same (40). A future child with a higher `support_speed` would come out too slow, never too fast.
4. `std::atof` depends on the locale; all values are whole numbers ("60%", "100%").

**Expected result (computed): 266 presets change, all slower.** Anycubic 15, Artillery 13, Comgrow 8, Creality 88, FLSun 12, Lulzbot 8, MagicMaker 4, Prusa 46, Qidi 15, Raise3D 6, RatRig 29, Sovol 17, UltiMaker 3, Voxelab 2.
- Full table: `/tmp/claude-1000/s/127075739499/scratchpad/plans/profiles-support-interface-expected.csv`
- Its script: `/tmp/claude-1000/s/127075739499/scratchpad/plans/profiles-support-interface-sim.py` (run with `python3 -I` in the root of the source tree; the last list goes to stderr)

Interactions: `support_interface_speed` only sets a speed. Gradients, Local-Z, color_core, Arachne/classic and the tower are not touched. Tree supports of the listed foreign printers print their interface slower. Times get a little longer.
Old projects keep the value stored in them; the preset then shows as changed.

If C is not finished cleanly tonight, leave it out completely. The old state is ugly but not dangerous.

## 2. Part A: start G-code without waiting for the nozzle

Read in `GCode.cpp` about 3330: for Marlin the program writes the nozzle temperature **without** wait before the start G-code, and the waiting M109 after it (3366) only for Bambu printers. A start G-code with a priming line therefore must wait by itself.

| Printer | Finding | Action | Source |
|---|---|---|---|
| Flashforge AD5M, AD5M Pro, AD5X | fault, fixed upstream | M104 to M109 | https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/v2.5.4/resources/profiles/Flashforge/machine/fdm_adventurer5m_common.json |
| Flashforge Adventurer 3, Guider 2s | false alarm: `M7`/`M6 T0` wait (comments in the Guider code say so; the maker's own slicer has the same code) | leave, teach the checker | https://github.com/FlashForge/Orca-Flashforge |
| Dremel 3D45 | fault | add M109 | below |
| Folgertech FT-5, FT-6, i3 | fault | add M109 | below |
| Chuanying X1 (4) | same code as AD5M, unchanged upstream, no official source | **leave**, listed as open | none |

**Flashforge**: in the line `machine_start_gcode` replace `M104 S[nozzle_temperature_initial_layer]` by `M109 S[nozzle_temperature_initial_layer]`. Nothing else differs from upstream. Exactly these nine files in `resources/profiles/Flashforge/machine/`:
`fdm_adventurer5m_common.json`, `Flashforge Adventurer 5M 0.25 Nozzle.json`, `Flashforge Adventurer 5M 0.8 Nozzle.json`, `Flashforge Adventurer 5M Pro 0.25 Nozzle.json`, `Flashforge Adventurer 5M Pro 0.8 Nozzle.json`, `FlashForge AD5X 0.25 nozzle.json`, `Flashforge AD5X 0.4 nozzle.json`, `Flashforge AD5X 0.6 nozzle.json`, `Flashforge AD5X 0.8 nozzle.json`.
Do **not** touch `fdm_flashforge_common`, `fdm_adventurer3_common`, `fdm_adventurer4_common` or `Guider 2s`: they contain the same M104, but the Adventurer 3, 4 and Guider codes wait with M6 and `fdm_flashforge_common` has its own M109 a few lines later (read).
Disagreement to know: FlashForge's own slicer still has M104 for the AD5M 0.4 and AD5X. M109 only adds a wait, so it is safe in both cases (assumed for the firmware, not tested). The upstream pull request number was not found (request limit).

**Dremel 3D45** (`resources/profiles/Dremel/machine/Dremel 3D45 0.4 nozzle.json:113`) and **Folgertech** (`resources/profiles/Folgertech/machine/fdm_folgertech_common.json:132`): put as first line of the start code
`M109 S[nozzle_temperature_initial_layer] ; wait for the nozzle\n`
Reason: both codes are copies from Cura, and Cura itself writes the heating with wait before the start code (`material_print_temp_prepend` and `material_print_temp_wait`, both true by default, not overridden in the two definitions). That line was lost when the code was copied.
- https://raw.githubusercontent.com/Ultimaker/Cura/main/resources/definitions/fdmprinter.def.json
- https://raw.githubusercontent.com/Ultimaker/Cura/main/resources/definitions/folgertech_FT-5.def.json
- https://raw.githubusercontent.com/metalman3797/Cura-Dremel-Printer-Plugin/master/resources/definitions/Dremel3D45.def.json
- https://marlinfw.org/docs/gcode/M109.html
No start code from the makers themselves was found. Upstream 2.5.4 still has the fault.

**Two typing faults, copied from upstream 2.5.4**
- `resources/profiles/Folgertech/machine/Folgertech i3 0.6 nozzle.json:15`: `"20x0"` to `"200x0"` (corner of the bed)
- `resources/profiles/Flashforge/machine/Flashforge Adventurer 3 Series 0.6 nozzle.json:9`: default process `0.20mm ...` does not exist; use `0.30mm Standard @Flashforge AD3 0.6 Nozzle`

Seen, left alone: Folgertech primes up to X250 also on the 200 mm wide i3. Upstream has the same. No source for the right length, so it stays on the open list.

## 3. Refresh from OrcaSlicer 2.5.4 (later)

Method: comparison by file hash and about 300 single raw files. No mass download, since only single files are allowed.

| Maker | Version ours to 2.5.4 | Models | Copying one printer |
|---|---|---|---|
| Prusa | to 02.04.00.24 | 11 to 20 | MK4S, CORE One, CORE One HF: machine values already identical. INDX needs unknown placeholders |
| Sovol | to 02.04.00.11 | 13 to 13 | SV08, SV06 ACE: only list lengths differ. Nothing to gain |
| Anycubic | 02.03.01.14 to 02.04.00.11 | 15 to 22 | Kobra S1: only the filament change code is new. **Vyper: never overwrite, ours is better** |
| Flashforge | 02.03.01.10 to 02.04.00.14 | 9 to 13 | part A takes the important change |
| Creality | 02.03.01.10 to 02.03.02.92 | 32 to 57 | K1C, K2 Plus: many real changes (speed, acceleration, retraction, start code) |
| Elegoo | to 02.04.00.15 | 16 to 18 | Centauri 2 new |
| Qidi | to 02.04.00.23 | 9 to 13 | **Q2 would not slice**: `chamber_minimal_temperature` is unknown here |

Why not tonight:
- 7388 JSON files here, 14949 there; almost none identical: new setting ids, sorted keys, renamed filament presets ("Flashforge Generic PLA" to "Generic PLA @Flashforge"). User presets that inherit from old names depend on `renamed_from`.
- Our program knows 816 options, 2.5.4 knows 997; 248 names are new. Most unknown keys are ignored without harm. Types changed for: accel_to_decel_enable/factor, enable_arc_fitting, flush_multiplier, ironing_speed, max_volumetric_extrusion_rate_slope (+ segment length), nozzle_type, nozzle_volume, slow_down_layers, top_solid_infill_flow_ratio, travel_speed_z and extrusion_rate_smoothing_external_perimeter_only.
- An unknown placeholder in G-code is the real danger: slicing stops.

Path for later: a script that copies one printer with its whole chain into a branch, adds `renamed_from`, runs the checker with the placeholder test (part F), slices a cube, and shows start, end and change code side by side. Best together with the move to 2.5. First candidate: Creality K1C/K2 Plus.

Licences (read): OrcaSlicer, BambuStudio, PrusaSlicer, Orca-Flashforge AGPL-3.0, copying is allowed with notice. The newer collection `prusa3d/PrusaSlicer-settings-non-prusa-fff` has **no licence**: evidence only, copy nothing. The Snapmaker profile repository has no licence file.

## 4. Bambu Lab and `include`

### 4.1 Finding
2.5.4 keeps start, end, change, layer and timelapse G-code in templates: `"include": ["Bambu Lab X1 Carbon 0.4 nozzle template machine_start_gcode", ...]`. The template has type machine, `instantiation` false and one G-code key.
Our loader drops `include` silently. A new profile would then use the start code of `fdm_machine_common`. That is dangerous on a Bambu printer, because nothing complains.

### 4.2 Part D: port the loader
Upstream v2.5.4: `Config.cpp:977-978`, `PresetBundle.cpp:8718-8729` (reading) and `resolve_vendor_preset` at 8027 (applying). BambuStudio v02.09.02.65 `PresetBundle.cpp:6941-6970` does the same.

1. `Preset.hpp`: `#define BBL_JSON_KEY_INCLUDES "include"`
2. `Config.cpp`, after the `inherits` branch:
```cpp
else if (!load_inherits_to_config && boost::iequals(it.key(), BBL_JSON_KEY_INCLUDES)) {
    key_values.emplace(BBL_JSON_KEY_INCLUDES, it.value().dump());
}
```
3. `parse_subfile`, order as upstream: parent, then each include in the listed order, then own keys. Between `config = *default_config;` and `config.apply(config_src);`:
```cpp
for (const std::string &name : includes) { // parsed from key_values: an array of names or one bare name
    const DynamicPrintConfig *found = nullptr;
    if (auto it = config_maps.find(name); it != config_maps.end()) found = &it->second;
    else if (base_bundle != nullptr)
        if (auto it = base_bundle->m_config_maps.find(name); it != base_bundle->m_config_maps.end()) found = &it->second;
    if (found == nullptr) { /* see below */ }
    // only what the template states itself, not the defaults around it
    const DynamicPrintConfig &defaults = presets_collection->type() == Preset::TYPE_PRINTER ?
        presets_collection->default_preset_for(*found).config : presets_collection->default_preset().config;
    config.apply_only(*found, found->diff(defaults));
}
```
   Upstream stores this difference in its own `include_maps`; taking it from `config_maps` gives the same result, as long as the template is listed before its user (the case in BBL.json 2.5.4).
4. **Deviation from upstream**: a missing include is only an error message there and the preset still loads. For a **printer** we count the error (`++m_errors`), log it and leave this preset out (`return reason;` with an empty reason, before `config_maps.emplace`). Reason: otherwise it runs with a foreign start code. For process and filament: as upstream.
   If a left-out printer is itself a parent, its children fail with "can not find inherits" and stop the vendor. No such file exists today; test it.

No preset we ship uses `include` (checked, U1 profiles too), so nothing changes today.

### 4.3 Still missing before new X1/P1/A1 profiles can be used
- placeholders `flush_temperatures`, `flush_volumetric_speeds` in the filament change code (upstream `GCode.cpp` 1446, 11019, 11367)
- `extruder_clearance_max_radius`: we ignore it, the new files no longer have `extruder_clearance_radius`
- two values per nozzle (Standard / High Flow, `printer_extruder_variant`); nozzle_type and nozzle_volume as lists
- P2S/H2S: more placeholders (`min_vitrification_temperature`, `max_print_z`, `initial_filament_id` ...)
- H2D, H2C, X2D: two nozzles, need nozzle grouping
Our present X1C, P1S, P1P, X1E, A1 and A1 mini presets (codes from 2024) keep working. **Do not replace them now.** Everything here belongs to the move to 2.5.

## 5. Part E: show only what a printer can do

### 5.1 What the presets say (computed, 720 printers)
346 single nozzle, no change code; 217 manual (M600, PAUSE or `manual_filament_change`); 68 single nozzle with some automatic change code; 89 with two or more nozzle entries.

An empty change code does **not** mean "cannot": a Klipper printer with a filament changer answers the plain T command. So an empty code must not be locked. RatRig IDEX "COPY MODE"/"MIRROR MODE" prints the same with both heads and cannot mix.

### 5.2 One rule, in the library so that window and check agree
New header `src/libslic3r/PrinterMixing.hpp`, no dependencies on the window:
```cpp
enum class MixingAbility { Tools, Changer, Unknown, ByHand, No };
MixingAbility mixing_ability(size_t nozzles, bool manual_change, const std::string &change_gcode, const std::string &printer_model);
```
1. model contains "COPY MODE" or "MIRROR MODE": `No`
2. nozzles > 1: `Tools`
3. `manual_change`: `ByHand`
4. change code without comments has a line starting with M600, M601, M0, M1, M25, M125, M226, PAUSE or COLOR_CHANGE: `ByHand`
5. code empty after removing comments: `Unknown`; else `Changer`

Known gaps: Volumic copy modes carry the plain model name (`EXO42 IDRE`) and count as `Tools`; compare the preset name in the window too. Adventurer 3 has two nozzle entries for one nozzle and counts as `Tools`.

### 5.3 Places
**Note under the printer.** `Plater.cpp` about 2380, in the block that builds `vsizer_printer`: today `vsizer_printer->Add(hsizer_printer, ...)` then `AddSpacer(FromDIP(10))`. Insert between them a `Label* m_text_printer_untested` (new member beside `combo_printer`, 1285), grey, small, wrapped. Parent: `p->m_panel_printer_content`.
- Text: "Not tested on a real printer. Please watch the first print."
- Tooltip: "Trolli Slicer has only been tested on the Snapmaker U1. The values for this printer come from its maker or from OrcaSlicer."
- Set in `Sidebar::update_all_preset_comboboxes` (3576), directly after `is_snapmaker_u1` is known (3594): `Show(!is_snapmaker_u1)`, then lay out the printer panel. Keep that test exactly as it is. User presets made from the U1 keep `printer_model`, so they show no note. Other Snapmaker models do show it.
- The function runs on every printer change (`Sidebar::update_presets`, `TYPE_PRINTER`, 3850).
Setup assistant (`resources/web/guide/21/`): not tonight; the sidebar is seen before every print.

**Lock the add button.** The visible panel is "Color Mixing" (`m_panel_color_mix_title`, built about 6515). The older "Mixed Filaments" panel is always hidden (7509), so its buttons need nothing.
`m_btn_add_color_mix->Enable(can_add)` stands in three places: 4197, 7043, 8228. Make one helper `Sidebar::can_add_color_mix()` = old condition && ability is not `ByHand` or `No`, and use it there. `m_bpButton_add_filament` keeps the old condition.
A locked button shows no tooltip on Linux, so put a line at the top of the list (`update_color_mix_panel`):
- ByHand: "This printer changes filament by hand. A mix or gradient needs hundreds of changes, so new mixes are switched off."
- No: "Both heads print the same in this mode, so colors cannot be mixed."
- Changer: "This printer changes filament in one nozzle. Mixes and gradients take long and use much filament." (not locked)
- Unknown: "Only works if this printer has a filament changer." (not locked)
Existing mixes stay visible, editable and deletable. Never delete a row because of a printer change: paint would be lost. Call `update_color_mix_panel()` when the printer changes.

**Warning when slicing.** Other ways to create a mix exist (`ObjColorDialog.cpp:421`, `MixedFilamentBatchDialog.cpp`, `MixedColorMatchPanel.cpp`, loaded projects). So add to `Print::validate` (1614), at the end, only if `warning && warning->string.empty()`: ability is `ByHand` or `No` and any region of any object uses a mixed filament (test as at 1663, for wall, sparse and solid infill). Text: "This plate uses mixed colors, but this printer changes filament by hand. It will stop for every change." A warning, not an error: G-code does not change, and nobody is stopped who wants it.
Values are in PrintConfig: `manual_filament_change` (hpp 1315), `change_filament_gcode` (1318), `printer_model` (1492).

U1: four nozzles, `Tools`, no text, no lock, no warning.

## 6. Part F: checker (`trolli/tools/profilecheck/check.py`)
Today: 720 printers, 243 findings, exit 1 (run).
1. Percent: read the erased keys from the `handle_legacy` block. Erased key: "uses the value of the parent". Other key: "the percent sign is dropped, N percent becomes N". `support_interface_speed`: no finding once part C is in. Keys that part 1.3 leaves alone: a separate "known, left on purpose" list with the reason, not counted.
2. `cold()`: accept `M6`/`M7` as a wait for Flashforge and Dremel **only**. In general M6 is a tool change. The 3D45 code has no M6, so its fault stays visible until repaired.
3. New: every name in `[...]` and `{...}` of the G-code keys must be a config key or a placeholder the program sets. Collect the latter from `GCode.cpp` (`placeholder_parser().set("...")` and `config.set_key_value("...")`). Start as information only; `local` variables in `{ }` blocks give false alarms. Allow names that are joined across a line end (`outer_wall_volumetric_speed` followed by a number is no fault).
4. New: `default_print_profile` must exist (would have found the Adventurer 3 fault); corners of `printable_area` must span an area of plausible shape (would have found `20x0`).
5. `include`: resolve like the loader; report only a missing template.
6. Exit code 1 only for real findings.
Expected left over: Chuanying X1 cold start.

## 7. Part G: weekly watcher (`trolli/tools/profilecheck/watch.py`)
Read-only, Python standard library, nothing executed that was downloaded.
- Call: `watch.py --out FOLDER [--list watched.json]`. Writes only `report.md` and `state.json` into FOLDER. Never edits profiles, never commits.
- `watched.json`: OrcaSlicer (tag) with Prusa MK4S/CORE One, Creality K1C/K2 Plus, Qidi Q2, Sovol SV08, Elegoo Centauri, Anycubic Vyper/Kobra S1, Flashforge AD5M/AD5X, Bambu X1C/P1S/A1; plus the repository of the Snapmaker U1 profiles.
- Steps: (1) latest release (one API call); same tag as in `state.json`: finish. (2) file tree of the tag (one call; if `truncated` is true, ask per folder). (3) only files of watched printers and their chain whose hash changed, from raw.githubusercontent.com. (4) flatten the chain with `include`, compare with ours: speeds, accelerations, temperatures, retraction, bed, and start/end/change code as line differences. (5) mark keys and placeholders our program does not know.
- Limits: anonymous API allows 60 calls an hour, and HTTP 429 happened during this research. Wait as told by `Retry-After`, at most three tries, then end with exit 2 and "not checked". **Never report "no news" after a failed request.** Pause 0.5 s, at most 300 files, 2 MB each. Neutral User-Agent, no names or project details.
- Remote names go into file paths: allow only `resources/profiles/` without `..`. Remote text goes into the report as a code block.
- Upstream has a similar tool for ideas: `scripts/orca_profile_tool.py` (AGPL-3.0).
Do not set up a schedule tonight; the owner starts it or agrees to a timer.

## 8. Tests
1. **JSON**: all changed files still load; `git diff --stat` shows only the named files; one value per file.
2. **Checker** before and after: gone are Flashforge AD5M/AD5X, Dremel, Folgertech and the 25 first layers. No new finding.
3. **Part C against the table**: load all vendors with the new loader, write out `support_interface_speed` of every process preset, compare with the CSV: exactly 266 differences to before, each equal to the CSV, none faster. This is the main proof. The easiest carrier is a small test in `trolli/tools/tests/native` that calls `PresetBundle::load_vendor_configs_from_json(path, vendor, LoadSystem, rule, base)` for each vendor (OrcaFilamentLibrary first, as base).
4. **Unit tests** (temporary folder with a small vendor): percent in the parent and speed in the child; explicit number in the child cancels the percent; result never above the old value; include order parent, include, own; two includes; missing include drops the printer; a preset without either is unchanged. `mixing_ability` for: U1, K1C (M600), empty, X1C, comment only, RatRig copy mode.
5. **Byte comparison**: U1 projects of `slicetest/regress.sh` (gradient, color_core, Arachne, tree support, tower), old and new build: identical apart from date and version. Also one Prusa MK4S project.
6. **Slices** (short, build server): a cube on AD5M 0.4, AD5X 0.4, Dremel 3D45, Folgertech FT-5: `M109` stands before the first line with E > 0. Folgertech i3 0.6: bed is a rectangle. i3 Mega S: first layer walls F1200.
7. **Window** (test rig on the server, not the owner's screen): U1 no note and button on; Creality K1C note and button locked; Bambu X1C note, button on, hint; switch U1 project with a gradient to K1C and back: rows and paint still there, nothing overlaps in the sidebar at small width.

`ORCA_TOOLS` builds `Snapmaker_Orca_profile_validator`, which loads all vendors and reports errors. It is worth running once after C and D, if the build has it (option is OFF by default). It creates a `user` folder inside the profile folder, so run it on a copy.

## 9. Not done, and why
- **Chuanying X1**: probably the same fault as the AD5M, but no source. It stays on the checker list.
- **xy distance, RatRig speeds**: see 1.3.
- **Whole vendor refresh, new Bambu profiles**: see 3 and 4.3.
- **Locking all printers with an empty change code**: would lock out working filament changers.
- **Nothing here is proven on a real printer.** The note in part E says so to the user.

Questions for the owner:
1. Chiron, Kobra Max/Plus, X2, Genius Pro and FLSun SR print the first layer at 45 mm/s although their files ask for less. No official number was found. Leave (default) or use 20 like their sister models?
2. May the button for new mixes be locked on printers with filament change by hand (planned), or only show a warning?
3. Should the watcher run by itself every week once it has proven itself?
