<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Plan: package "walls" (print quality of walls, seams, supports)

Base: `step5`, branch `color-core`, HEAD `37c6f806b7` (clean). Nothing in the tree or on the server was changed; no build and no slice was run.
Marks: **[read]** = seen in source or diff. **[measured]** = counted in existing G-code on the server. **[assumed]** = not checked, check it while building.

Paths without a prefix are below `src/libslic3r/`. The diffs named here lie in
`/tmp/claude-1000/s/127075739499/scratchpad/walls-dl/`.

## 0. Decision in short

| Order | Item | Decision | Size |
|---|---|---|---|
| 1 | `retract_after_outer_wall` | now, switch | S, ~40 lines |
| 2 | `small_support_perimeter_speed` / `_threshold` | now, switch (threshold 0 = off) | S, ~60 lines |
| 3 | `top_surface_expansion` + margin + direction | now, switch (0 = off), only the part of `detect_surfaces_type` | M, ~120 lines |
| 4 | `seam_embedded_headroom` | now, switch (0 = off) | M, ~170 lines |
| 5 | `tree_support_soft_foot` | now, switch, marked experimental | M, ~110 lines |
| 6 | `shorter_travel_order` (ordering half of PR 16492) | now, switch, last; drop it first if time is short | M, ~380 lines |
| 7 | `wipe_inward` | later (recipe below) | L, ~1100 lines |
| 8 | wall reduction of PR 14929 | later | L |
| 9 | infill line joining of PR 16492 (`FillBase.cpp`) | later | L |

Never take: 14296's `fill_enclosed_top_feature_holes`; 14929's ungated shell checks; Bambu's always-on seam pin (`t = 1` with headroom 0),
midpoint sampling and 0.6 width factor; 15407's rewrite of `wipe_on_loops`. Each changes G-code with our options off.

Expect no miracle: the owner's cubes already have hardly any bulges at the sides. Item 1 aims at the loops that are *not* cut at a colour border.
None of these items cures the stripes on tops, the drops at the start of top lines, or infill showing through a top.

### Measured on existing G-code (0.4.0 and earlier test slices)
| Slice | Retractions | Outer wall ends left without retraction (travel > 0.05 mm) |
|---|---|---|
| x-plain | 6554 | 756 (+11.5 %), 612 of them to internal solid infill, 0.5 to 1 mm away |
| mybenchies | 27055 | 333 (+1.2 %) |
| base | 9069 | 88 (+1.0 %) |
| k-benchy | 12692 | 131 (+1.0 %) |

Each forced retraction costs about 0.15 to 0.2 s (1.5 mm at 30 mm/s twice, wipe, lift; estimate), so about 2 min of 3 h on x-plain.
Counted by `;TYPE:`; a wall whose end was moved onto the inner wall shows as "Inner wall" and is not in these numbers.

Support lines, layers after the first (k-benchy, organic, branch 2 mm): threshold 1.0 covers 2 %, 1.2 covers 5 %, **2.0 covers 46 %** (h-3wall: 5 / 12 / 68 %).
The 1.2 used by upstream testers would do almost nothing here.

Travel, current order against a 2-opt/or-opt search of my own (upper bound, crosses some borders the slicer keeps):
sparse infill 59.2 -> 48.2 m (base, of 408 m total travel), 92.0 -> 72.4 m (f-supp, of 511 m), 18.3 -> 16.3 m (mybenchies, of 822 m);
support 10.5 -> 9.3 m (k-benchy, of 355 m). Internal solid infill looked like -31 to -73 %, but its pattern is `monotonicline` with
`no_sort() == true` (`Fill/FillRectilinear.hpp`), so nearly all of that is out of reach. Real gain: 0 to 4 % of travel distance, well below 1 % of the time.

## 1. Rules for all items

**Byte identity.** The config block at the end of the G-code gets new lines for every new key, also when off. Compare without config block and time stamp.

**Where a new key goes** (anchors are the neighbours that exist today):
1. `PrintConfig.cpp`: definition. 2. `PrintConfig.hpp`: Region or Object class macro. 3. `Preset.cpp` ~930-990 `s_Preset_print_options` (missing = not saved in presets).
4. `PrintObject.cpp::invalidate_state_by_config_options` (missing = falls to "legacy", all steps invalid: slow, not wrong).
5. `src/slic3r/GUI/Tab.cpp`. 6. `src/slic3r/GUI/ConfigManipulation.cpp` for visibility. 7. `src/slic3r/GUI/GUI_Factories.cpp` ~128-175 for the per-object menu.
8. Vector keys per flow variant also in `process_flow_variant_options()` (`PrintConfig.cpp` ~7660).

`GCode::apply_region_config` builds its bindings from `keys_ref()`, so region keys reach `m_config` by themselves [read].
`PrintConfig.hpp` is included nearly everywhere: add **all** keys of this package in one go, then build once. Other packages edit the same files.

**Types.** Our tree has the non-nullable `ConfigOptionFloats` / `ConfigOptionFloatsOrPercents`; upstream diffs use `...Nullable`, `NOZZLE_CONFIG`, `FILAMENT_CONFIG`.
Use `this->process_flow_value(m_config.x)` and `EXTRUDER_CONFIG(x)`. Our `extrude_*` functions are `void f(GCodeString &gcode, ...)`, upstream returns `std::string`.

## 2. retract_after_outer_wall

Source: OrcaSlicer PR 16982, https://github.com/OrcaSlicer/OrcaSlicer/pull/16982, commit 82135af6ffdbc24d7a1b4b44a134f543002e9ff2, AGPL-3.0. File `pr16982.diff`.
Why the threshold exists: many short retractions cost time and grind filament. So it stays; only the travel off an outer wall ignores it.
Upstream ships it ON and hidden (`comDevelop`). We ship it OFF and visible.

**Config**: region, `coBool`, false. After `wipe_before_external_loop`: `PrintConfig.cpp:5073` block, `PrintConfig.hpp:1163`, `Preset.cpp:976`, `Tab.cpp:2703`.
`PrintObject.cpp`: into the `seam_position ...` group (~1246) that does `invalidate_step(psGCodeExport)`.

**GCode.hpp** beside `m_last_processor_extrusion_role` (638): `bool m_retract_after_last_path { false };`

**GCode.cpp**
1. Before `extrude_perimeters` (8307):
```cpp
// True if the nozzle leaves this wall from a visible outer wall.
static bool ends_on_outer_wall(const ExtrusionEntity &wall)
{
    if (wall.inset_idx == k_pointillism_path_inset_marker)
        return false; // hundreds of short pieces, each would retract
    const ExtrusionPaths *paths = nullptr;
    if (const auto *loop = dynamic_cast<const ExtrusionLoop*>(&wall))
        paths = &loop->paths;
    else if (const auto *multipath = dynamic_cast<const ExtrusionMultiPath*>(&wall))
        paths = &multipath->paths;
    if (paths != nullptr && paths->empty())
        return false;
    // Trolli Slicer: LocalZLoopPieces moved this end onto the inner wall, it is hidden already.
    if ((paths != nullptr ? paths->back().role() : wall.role()) == erPerimeter)
        return false;
    if (wall.inset_idx >= 0)
        return wall.inset_idx == 0;
    if (paths == nullptr)
        return wall.role() == erExternalPerimeter;
    return std::any_of(paths->begin(), paths->end(), [](const ExtrusionPath &p) { return p.role() == erExternalPerimeter; });
}
```
   The marker is defined at 5027, above this place. The first and third exits are ours, the rest is upstream's `is_outer_wall`.
2. Loop in `extrude_perimeters`, today `this->extrude_entity(gcode, *ee, "perimeter", -1., region.perimeters);`:
```cpp
const size_t size_before = gcode.size();
this->extrude_entity(gcode, *ee, "perimeter", -1., region.perimeters);
if (gcode.size() != size_before)
    m_retract_after_last_path = m_config.retract_after_outer_wall.value && !m_config.spiral_mode.value && ends_on_outer_wall(*ee);
```
   `GCodeString::size()` exists (`GCode/GCodeString.hpp:276`). The `spiral_mode` exit is ours: upstream has none, and I did not test spiral vase.
3. `_extrude`: directly after the `if (!m_last_pos_defined || ...) { ... travel_to ... }` block, before `if (gradient != nullptr) m_writer.travel_to_z(...)`:
   `m_retract_after_last_path = false;`
4. `_extrude` ~8541, gradient travel. A forced retraction may wipe first, so the direct low hop must not be used:
   `bool direct = !(m_retract_after_last_path && travel.norm() > SCALED_EPSILON) && unscale<double>(travel.norm()) < std::min(2., EXTRUDER_CONFIG(retraction_minimum_travel));`
   (without the length test a zero-length travel would go up and down once).
5. `needs_retraction` 9687, first line:
```cpp
const bool force_after_outer_wall = m_retract_after_last_path && travel.length() > SCALED_EPSILON;
if (!force_after_outer_wall && travel.length() < scale_(EXTRUDER_CONFIG(retraction_minimum_travel)))
```
   The existing branch "force to retract when leave from external perimeter" (~9770) then returns true. It tests `m_last_processor_extrusion_role`, the role of the last path;
   a wall that ends in a gap-fill or inner role does not reach it, which is right.
6. Clear the flag where the tool changes: `set_extruder` after the `need_toolchange` check (~9870), and beside both `m_last_processor_extrusion_role = erWipeTower;` (7035 in `emit_local_z_toolchange`, 7373).
7. Calibration: after `m_calib_config.clear();` (2729) set the key to false for `Calib_PA_Line`, `Calib_PA_Pattern`, `Calib_PA_Tower`, `Calib_Retraction_tower`
   (compare `print.calib_mode()`), otherwise it hides what the tests should show. Enough for our case; upstream also sets it in `Plater.cpp` and `CalibUtils.cpp`.

**Interactions.** Lower gradient pass: the travel goes at the top of the layer (`m_nominal_z`), the wipe rises to `m_gradient_wipe_z` first (`Wipe::wipe`), both exist. Upper pass: like an ordinary wall.
Cut gradient walls: hidden ends are left alone. Prime tower: flag cleared. Closed body: `body_config` keeps the key, and its outermost loop has `inset_idx` 0 like any other region's, so this hidden wall would retract too [assumed from the shared wall code];
set `body.retract_after_outer_wall.value = false;` in `ColorCore.cpp::body_config`. Classic sets `inset_idx = loop.depth` (`PerimeterGenerator.cpp:257`), Arachne sets it at 514-546: both work [read]. Supports: untouched.

**Test.** Off: identical. On: x-plain, mybenchies: outer ends left without retraction must drop to about 0 (script `walls-py/leave.py`), retractions rise by about the table above, not more;
nozzle never below printed plastic (`cells.py`, `gcheck`). Port the three cases of `tests/fff_print/test_gcode.cpp` in the diff (short travel, layer change, overhang wall) and add one for a run that ends inside. Print: one plain cube, on/off.
**Risk** low to medium: more retractions mean more wear and, if the filament strings, more fine strings.

## 3. small_support_perimeter_speed / small_support_perimeter_threshold

Source: PR 13459, commit 1882861a985b4b411d54dfd97cc4c81ab4f9cdad, plus fix PR 18451, commit 906a857e6230866d58a4c443f604d7be1a4d93b8. Files `pr13459.diff`, `pr18451.diff`.

**Config**: **object** config (that is the fix of 18451; not the region, not `Layer::is_perimeter_compatible`).
- speed: `coFloatsOrPercents`, `{FloatOrPercent{50., true}}`, min 1, `ratio_over = "support_speed"`, mm/s or %.
- threshold: `coFloats`, `{0.}`, min 0, mm. 0 = off.
- Places: `PrintConfig.cpp` after `support_speed` (5830) and in `process_flow_variant_options()` after `"support_interface_speed"` (7680); `PrintConfig.hpp` after `support_interface_speed` (944); `Preset.cpp:943`;
  `PrintObject.cpp` beside `support_interface_speed` (1259, psGCodeExport); `Tab.cpp` after 2861; `ConfigManipulation.cpp` after 791 with `have_support_material`; `GUI_Factories.cpp:147`.
  Do not add them to the legacy percent list at `PrintConfig.cpp:7847`.
- The brim depends on `support_speed` through posSupportMaterial (925 ff.); these keys do not change the brim.

**Code**, `GCode::extrude_support` (8356). Replace `const double speed = -1.0;`. Do **not** copy upstream's `static const auto ... = [&]`: a static lambda keeps references to the first call.
```cpp
const double small_length = SMALL_PERIMETER_LENGTH(this->process_flow_value(m_config.small_support_perimeter_threshold));
const auto   speed_for    = [&](double length, ExtrusionRole role) {
    if (small_length <= 0. || length > small_length ||
        (role != erSupportMaterial && role != erSupportMaterialInterface && role != erSupportTransition))
        return -1.;
    const double base  = role == erSupportMaterialInterface ? support_interface_speed : support_speed;
    const auto   small = this->process_flow_value(m_config.small_support_perimeter_speed);
    const double speed = small.value == 0 ? 0.5 * base : small.percent ? 0.01 * small.value * base : small.value;
    return speed > 0. ? speed : -1.;
};
```
Pass `speed_for(path->length(), role)` and the same for multipath and loop. Both speed variables already exist there and are unused today. For `extrude_loop` a value other than -1 skips `small_perimeter_speed`, whose rule asks for `speed == -1`.
Today's wall rule at 7966 also acts on support *loops* when `small_perimeter_threshold > 0`, but `speed_for_path` limits it to walls; leave it.

**Limits.** The first layer keeps `initial_layer_speed` (override in `_extrude` ~8750). The length counts the whole path; organic trunks may print two circles in one path (`tree_supports_generate_paths`), so 2 mm branches need about 2.0, not 1.0. Say that in the tooltip.
Gradients, body, tower: no contact. `Model::findMaxSpeed` (3490) feeds the brim only: leave it out.

**Test.** k-benchy, threshold 0: identical. Threshold 2 and 50 %: about 46 % of the support lines at 75 mm/s, none on layer 1, nothing but support lines changed. **Risk** low; prints a little longer.

## 4. top_surface_expansion, _margin, _direction

Source: PR 14296, commit 20a66fa99bb77136a4d0930708a94dba3d81e412, in the final form of PR 14929, commit 6489b4cad3e4935f71369500c75b5763b423c1c3. Files `pr14296.diff`, `pr14929.diff`.
Purpose: under a letter or knob in the middle of a top, the top lines run through instead of ending around it.

**Config**: region. Expansion `coFloat` 0, min 0. Margin `coFloat` 0, 0..10. Direction `coEnum` `inward_and_outward` | `inward` | `outward`, default the first. Texts and enum maps: `pr14296.diff` lines 95-160 (`PrintConfig.cpp`), 160-190 (`.hpp`).
Places: after `top_surface_density` (`PrintConfig.cpp:6262`, `PrintConfig.hpp:1065`), `Preset.cpp:930`, `Tab.cpp` after `top_shell_thickness` (2789), `ConfigManipulation.cpp` after 675 (toggles as in the diff), `GUI_Factories.cpp:155`.
`PrintObject.cpp`: beside `top_shell_thickness` (1135), posPrepareInfill. The posPerimeters part of 14929 is not needed without its wall change.

**Code**: `PrintObject::detect_surfaces_type`, after the `cracks` block (ends with `surfaces_append(top, diff_ex(top_polygons, bottom), stTop);` and two braces), before `#ifdef SLIC3R_DEBUG_SLICE_PROCESSING`:
```cpp
const PrintRegionConfig &region_config = layerm->region().config();
if (const double expansion = region_config.top_surface_expansion.value;
    expansion > 0. && region_config.top_shell_layers.value > 0 && region_config.top_surface_density.value > 0. && !top.empty()) {
    const ExPolygons tops       = union_ex(to_expolygons(top));
    const int        wall_loops = region_config.only_one_wall_top.value ? std::min(region_config.wall_loops.value, 1) : region_config.wall_loops.value;
    const double     wall_band  = wall_loops <= 0 ? 0. : double(layerm->flow(frExternalPerimeter).scaled_width()) +
                                  double(layerm->flow(frPerimeter).scaled_spacing()) * double(wall_loops - 1);
    const double     margin     = scale_(region_config.top_surface_expansion_margin.value);
    const float      min_top    = float(layerm->flow(frTopSolidInfill).scaled_width());
    const auto       direction  = region_config.top_surface_expansion_direction.value;
    ExPolygons grown;
    for (const ExPolygon &island : union_ex(layerm_slices_surfaces)) {
        const ExPolygons infill_region = wall_band > 0. ? offset_ex(island, -float(wall_band)) : ExPolygons{island};
        const ExPolygons island_top    = intersection_ex(tops, infill_region);
        if (opening_ex(island_top, min_top).empty())
            continue; // only walls are open to the top here
        ExPolygons expanded = offset_ex(island_top, float(scale_(expansion)));
        if (direction != TopSurfaceExpansionDirection::InwardAndOutward) {
            ExPolygons outline;
            for (const ExPolygon &ex : island_top)
                outline.emplace_back(ex.contour);
            outline  = union_ex(outline);
            expanded = direction == TopSurfaceExpansionDirection::Inward ? intersection_ex(expanded, outline) :
                                                                          diff_ex(expanded, diff_ex(outline, island_top));
        }
        append(grown, intersection_ex(expanded, margin > 0. ? offset_ex(infill_region, -float(margin)) : infill_region));
    }
    ExPolygons new_top = diff_ex(union_ex(tops, grown), to_expolygons(bottom));
    top.clear();
    surfaces_append(top, std::move(new_top), stTop);
}
```
Our tree has no Clipper2 (`offset_ex_2` does not exist) [read]; `offset_ex` uses miter joins by default (`ClipperUtils.hpp:19`), the same join as upstream asks for.
The wall area is safe: `LayerRegion::slices_to_fill_surfaces_clipped` cuts every surface with `fill_expolygons`, so expanded tops never overlap walls [read]. With `only_one_wall_top` (on in the owner's profile) the inner walls around the feature stay; only item 8 would remove them.

**Interactions.** Painted and gradient regions: the growth is clipped to the slices of its own region, so a top never grows under another colour. Colours on flat faces (`Fill.cpp` ~1215) then also mix lines hidden under the feature: harmless, a few more swaps [assumed].
`ShowThroughScan.cpp:125` treats every `stTop` as visible, so its hints may count hidden area; accept, note it. Closed body: set `body.top_surface_expansion.value = 0.;` in `body_config`. Shells below a larger top grow too, which costs plastic. Arachne, classic, supports, tower: no contact.

**Test.** 0: identical (base, x-flat, x-stripes, k-own). New project needed: plate 60 x 40 x 3 mm with a 10 mm knob and raised text, expansion 5: top lines run through under the features; two islands, one covered: no growth across the gap; bottom surfaces unchanged. **Risk** low when off, medium when on.

## 5. seam_embedded_headroom

Source: Bambu Studio 2.9.2 (AGPL-3.0), https://github.com/bambulab/BambuStudio, commits 847cd831d31987c1ed76a1bf9d0a5a95a9ef6871 and 8a5bf13d597f7278cafbf1bb71bdcec12c2e2d4b.
Files `bbl_SeamPlacer.cpp/.hpp`, `seam_847cd831.patch`, `seam_8a5bf13d.patch`.
Purpose: the flow is unsteady just after a tool change. If a seam can hide at the joint of two parts, choose the hidden point that is followed by the most hidden wall.

**Config**: object, `coFloat`, 0, 0..100 mm. Bambu's own profiles use 10. After `seam_position`: `Tab.cpp:2685` group Seam, `GUI_Factories.cpp` object list "Quality", `PrintObject.cpp` `seam_position` group (psGCodeExport), `Preset.cpp`.

**Changes in `GCode/SeamPlacer.hpp`**: `Perimeter`: `bool print_clockwise = false;`. `SeamCandidate`: `float embedded_headroom = 0.f;`.
`SeamPlacer`: `embedded_distance_threshold = -0.5f`, `embedded_oversampling_distance = 0.5f`, `embedded_headroom_quantum = 0.5f`, `embedded_headroom_tolerance = 1.0f`.

**Changes in `GCode/SeamPlacer.cpp`**
1. Copy `calculate_polygon_angle_on_edge` (bbl 503-525).
2. `process_perimeter_polygon` (457): new parameter `const AABBTreeLines::LinesDistancer<Linef> *embedding_distancer`. `perimeter.print_clockwise = was_clockwise;`.
   Turn `std::queue<Vec3f> oversampled_points` into a queue of `{Vec3f position; float local_ccw_angle;}`; enforcer samples keep angle 0, as today.
   In `if (orig_point)`: if the distancer is given and the edge is not enforced, sample as bbl 606-624, with **our** factor `0.65f * perimeter.flow_width`. Leave out the midpoint rule.
3. `gather_seam_candidates` (1091): create the distancer only if the option is > 0 and more than one region of the layer has walls (rule as `regions_with_perimeter > 1` in 1135 ff.).
   Pass `nullptr` for body regions (`ColorCore::is_body(...)`): their walls are hidden all around, samples would only cost time.
4. Comparator. In `is_first_better` after the two "prefer hidden points" rules: `if (const int qa = int(a.embedded_headroom / SeamPlacer::embedded_headroom_quantum), qb = int(b.embedded_headroom / SeamPlacer::embedded_headroom_quantum); qa != qb) return qa > qb;`
   In `is_first_not_much_worse` at the same place: `if (b.embedded_headroom - a.embedded_headroom > SeamPlacer::embedded_headroom_tolerance) return false;`. With the option off all values are 0 and both rules do nothing.
5. Copy `compute_embedded_headroom` (bbl 1098-1152), but take the direction from `points[start_index].perimeter.print_clockwise`. Bambu uses a global setting; we have `wall_direction` and `overhang_reverse` per region.
   `extract_perimeter_polygons` returns the points in the order of the loop, and `GCode::extrude_loop` prints the loop as stored (it turns it only for spiral vase) [read], so `was_clockwise` is the real direction.
6. `calculate_overhangs_and_layer_embedding` (1135): after the loop over the points, if `should_compute_layer_embedding` and the option is > 0, call it once per perimeter (`current = points[current].perimeter.end_index`).
7. `align_seam_points` (~1455), after the enforcer rule for `t`: `if (point.embedded_headroom > 0.f) t = 1.f;`. This is Bambu's first version. The second pins every hidden seam even at 0 and would change our G-code.
8. Clean rings (`clean_ring_for_distance`, 8a5bf13d) for the two distancers only if the option is > 0. That commit's removal of the region check does not concern us, ours never had it.

**Limits.** No effect with one region per layer. No effect on gradient walls that are cut at colour borders: there the seam is only an anchor (`LocalZLoopPieces::order`). It helps two-colour models and gradient parts beside plain ones.
Candidates are taken from the whole layer before the Local-Z passes, so nothing changes in the passes. Classic and Arachne: both. Tower and supports: no contact.
**Test.** 0: identical (x-stripes, k-own, mybenchies). 10: on a two-colour cube the seam lies on the joint, followed by up to 10 mm hidden wall in print direction, also with `wall_direction` clockwise. Bambu's patch has no test; add one to `tests/fff_print/test_seamplacer.cpp`. Compare slicing time.
**Risk** medium when on, low when off.

## 6. tree_support_soft_foot (experimental)

Source: Bambu Studio commits b931ec63022703c4b11f75f9156e1a2b2b5aa3f8 and 1942544651d2a2cdaab508d7650f2bbb0dba5b9b. File `bbl_TreeSupport3D.cpp` 5155-5235, call at 5737-5739.

**We already have a flared foot.** Ours grows the trunk while the path is searched, up to 3.75 mm radius at about 40 degrees. Bambu replaced it by a smaller one: trunk + 1.2 mm, about 12 degrees on average, drawn as circles after slicing.
Bambu's reasons: less risk of breaking and about 6 % faster support generation (their numbers). The price: **less contact with the bed**. `tree_support_auto_brim` is offered for normal trees only (`ConfigManipulation.cpp:764`), so organic trees get no brim in exchange. Hence off, and not recommended until printed.

**Config**: object, `coBool`, false. After `tree_support_branch_diameter_organic`: `PrintConfig.cpp:6055`, `PrintConfig.hpp:1004`, `Preset.cpp:985`, `PrintObject.cpp:1094` (posSupportMaterial), `Tab.cpp:2973`, `ConfigManipulation.cpp:767` list (organic only).
**Code**
1. `Support/TreeSupportCommon.hpp`: `bool soft_foot { false };` in `TreeSupportMeshGroupSettings`, set near line 91; same member in `TreeSupportSettings` (initialised beside `bp_radius`, 295) and in its `operator==` (512).
2. `Support/TreeSupport3D.cpp:1695`: `bool increase_bp_foot = !config.soft_foot && planned_foot_increase > 0 && current_elem.to_buildplate;`
3. 1844: `if (!config.soft_foot && config.layer_start_bp_radius > layer_idx && ...`
4. Copy `append_organic_plate_foot_slices` before `organic_draw_branches` (3666). It uses `support_element_radius`, `make_circle`, `bp_radius`, `layer_height`, `result_on_layer`; all exist here (`make_circle(double radius, double error)`, `Polygon.hpp:290`).
5. ~3869, between `slice_mesh(...)` and `bottom_contacts.clear();`: `if (config.soft_foot && branch.has_root) append_organic_plate_foot_slices(branch.path, config, layer_begin, slices);`
   The loop below then cuts the circles off the model and the bed edge, as in Bambu.
Leave `merge_support_element_states` (2077) and `recommendedMinRadius` in `TreeModelVolumes.cpp:205` alone; Bambu states that the foot value stays 0 there [read as comment, not proven for ours].

**Interactions.** Organic trees only. With a raft the root stands on the raft: test f-raft. Gradients, body, tower: none.
**Test.** Off: identical (k-benchy). On: radius of the roots on layer 1 about trunk + 1.2 mm, no layer above 6 mm wider than before, no support inside the model. Print before anyone recommends it.
**Risk** medium: supports can come off the bed.

## 7. shorter_travel_order

Source: PR 16492, commit 69193d5681fddf8ed3d63bf510bb307c21f5a0d1. File `pr16492.diff`, only `ShortestPath.cpp/.hpp`.
Upstream has no option and changes nearly every G-code. We take the search as a second function and call it only with the switch on.

**Config**: object, `coBool`, false, `comAdvanced`. Quality > Walls and surfaces, after `max_travel_detour_distance`. psGCodeExport.
**Code**
1. `ShortestPath.cpp`: copy `chain_segments_exact`, `NearestPoints`, `improve_chain_by_local_search`, `chain_nearest_next`, `chain_travel`. New:
   `void chain_and_reorder_extrusion_entities_refined(std::vector<ExtrusionEntity*> &entities, const Point &start_near);` = drop entities without end points, `chain_extrusion_entities`, then the `improve` block of upstream's `chain_extrusion_entities_impl`, then `reorder_extrusion_entities`.
   Loops: `chain_extrusion_entities` clears the reverse flag of loops at its end; do the same after the search.
2. **Not** taken: the exact chain for 2 to 4 segments inside `chain_segments_greedy_constrained_reversals_` (it would change walls, tree supports and more with the switch off), `chain_points_with_postprocessing`, `OrderingStrategies` (we do not have it), `FillBase`.
3. `GCode::extrude_infill` (8343) and `extrude_support` (8377): `if (m_config.shorter_travel_order.value) ..._refined(extrusions, m_last_pos); else` today's call.
   In `extrude_support` skip the refined order when `support_fills.no_sort`.
**Side finding.** Our `extrude_support` reorders nested collections even if they are marked `no_sort` ("make sure loops are first", `TreeSupport.cpp:1760, 1786`); upstream checks the mark. Not repaired here because it changes G-code; ask first.
**Interactions.** Local-Z passes call the same `extrude_infill`, so the order changes there too; travel height is decided per path in `_extrude`, no change needed. Collections with `no_sort` or `set_reverse` keep order and direction through `can_reverse()`.
**Test.** Off: identical. On: same plastic per cell and colour (`compare.py`, `cells.py`), same set of lines, less travel in base and f-supp, not more retractions, slicing time. **Risk** medium for little gain: drop this one first.

## 8. Later: wipe_inward

Source: PR 15407, commit 3e1daccd7c567a0a3d2b5721841d30845f21307e, with PR 17160, commit 0b041740b1e2fa86bd605b457adbe83545607a0a. Final helper files: `final17160_WipePathHelpers.cpp` (47 KB) and `.hpp`.
**Is it safe?** With a guard yes, off by default yes. Why later: about 1000 lines of new geometry that needed a large fix within two months and that I only skimmed; and cut gradient walls end on the inner wall already. Item 1 comes first and is far smaller.
If it is wanted anyway:
- Take the version after 17160: only the stored wipe path changes, no extra moves. Keys `wipe_inward` (`coBool`, false) and `wipe_inward_distance` (`coFloatOrPercent`, 50 %, max 100, `max_literal` 2, `ratio_over` `outer_wall_line_width`), region, psGCodeExport.
- Guard in `extrude_loop`, after `m_wipe.path` is filled and **before** `m_gradient_wipe_z` is computed (~8135): only if `m_local_z_gradient == nullptr && !m_config.wipe_on_loops && !m_config.spiral_mode`. The neighbour in a gradient pass can be higher than the nozzle.
- Collect the printed walls in `extrude_perimeters` (`WipeInwardSupport`), with the "sandwich" part of 17160.
- `AABBTreeLines.hpp:354` `all_lines_in_radius` is not `const` here; the helper needs it `const`. Our polylines are 2D, no arcs.
- Do not take the shared `wipe_on_loops_destination` rewrite or the per-filament changes of `Wipe::wipe`.

## 9. Later: walls under the expanded top (14929) and joined infill lines (16492)

- 14929, `PerimeterGenerator.cpp`: with `only_one_wall_top` and expansion > 0 it removes inner walls over tops. Our Arachne branch (2157-2260) differs from upstream (`offset_top_surface + top_surface_min_width + perimeter_width*0.85`), and our cut gradient walls need an inner wall to hide their ends on. Needs its own plan.
- 16492, `Fill/FillBase.cpp`: `connect_infill` and `join_close_ends` change the lines themselves, not just their order; the inside-follows-gradient code works on those lines. No switch upstream.

## 10. Order of work and checks

1. All keys (sections 2 to 7) in one commit, one build. Slice base, B-base, x-plain, x-flat, x-lying, x-stripes, mybenchies, k-benchy, k-own, f-raft: identical to 0.4.0 without config block and time stamp. Only then go on.
2. Then the code, one commit per item, in the order of the table. After each: the same slices with the option off, plus the item's own test.
3. Together: items 1, 3 and 4 on, on x-stripes and mybenchies.
4. Open, save and reopen a project with all options set; per-object value for every object key; an old project must load with everything off.
5. The changelog says "switch, off, not printed yet" for each.

## 11. Not checked
No line of the code above was compiled. PR 16982 in spiral vase was not tested. Whether the owner's strings outside come from short travels off outer walls is unknown; item 1 may help or may add strings. The 0.15 to 0.2 s per retraction is an estimate.
