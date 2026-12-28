<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Work package zshift: brick layers and Z anti-aliasing

Base: the source folder, HEAD 37c6f806b7 (0.4.0, Snapmaker Orca 2.4.3). Line numbers below are from this commit.
Marks: **[read]** = read in source or on the page. **[assumed]** = reasoning, not tested. No build and no slice was run for this plan.

## 0. Result in short

| Feature | Verdict | How |
|---|---|---|
| Conflict guards + setting keys + `Print::validate` errors | build first | one helper in libslic3r, one dialog function in Plater, called from 6 places |
| Smaller base: `GCode::PathHeights` (abstract form of `LocalZGradient`) | build second, no G-code change | both features then only supply a height and a flow per point |
| Z anti-aliasing ("Smoother slopes") | experimental switch, off | port the ~120 lines of maths in OrcaSlicer `ContourZ.cpp`, not the 2,834-line refactoring around it |
| Brick layers | experimental switch, off | own marking step, ideas from three open implementations. No existing one is safe to copy |

Neither has been printed. Say so in the tooltip and in the changelog.
Order of value if time is short: guards + ZAA first (upstream has shipped its maths since May 2026), brick second (our own matching rule, more unknowns).

## 1. Sources, licences, patents

### 1.1 Z anti-aliasing [read]
| Source | State | Note |
|---|---|---|
| https://github.com/OrcaSlicer/OrcaSlicer/pull/12736 (AGPL-3.0) | merged 2026-05-02, in OrcaSlicer 2.4.0 | 2,834 changed lines, 49 source files: `ExtrusionPath::polyline` became `Polyline3` |
| Follow-ups #13452, #13508, #13510, #13450, #13766, #13446, #16461 | merged | must be part of our port, see 4.3. #13460 (`m_need_change_layer_lift_z`) and #13855 (Point3 getters) are not needed here |
| `src/libslic3r/ContourZ.cpp`, main at db9ef4684b (2026-12-24), 252 lines | read in full | the file to port from |
| https://github.com/adob/BambuStudio-ZAA | origin of the PR | not needed |
| Song, Ray, Sokolov, Lefebvre, arXiv 1609.03032 | the method | |
| fich-l/orcaslicer-nonplanar | other method, truly nonplanar tops | nozzle collisions, not for this version |

**Pick: OrcaSlicer main db9ef4684b.** It is the only released, repaired version.

Patent notes (Google Patents, claims read; **not legal advice**):
- US10005126B2 and US10899071B2 (Autodesk, priority 2014-03-19, listed active until 2035-12-23 and 2035-10-23). The independent claims cover a correction of the nozzle's *vertical position* that depends on the *slope of the object's surface*, different for rising and falling slopes, which removes thickness differences of the deposited material. Dependent claims: down by half the orifice width times the slope. The ZAA term `d += -half_width * sin(slope)` (option `zaa_minimize_perimeter_height`) is close to that wording. Whether ZAA falls under the claims is a question for a lawyer. The page lists only US members of the family.
- No patent of the ZAA authors turned up in two searches. That is not proof that there is none.

### 1.2 Brick layers [read]
| Source | State | Why not copied |
|---|---|---|
| https://github.com/OrcaSlicer/OrcaSlicer/pull/8181 (AGPL-3.0), head f3b0c40d70, +161/-14 | open since long, never merged, not mergeable | Arachne only; `std::sort` with a `<=` comparator (invalid order, users report hangs at 15 %); also raises layer 0; knows only the object's layer count, so it is wrong at local tops, islands and over supports; compares option pointers, so its dialog appears at every change |
| https://github.com/NanashiTheNameless/OrcaSlicer (AGPL-3.0), main 66eb88acf6 (2026-12-23) | best version inside a slicer | comparator repaired, `staggered_perimeter_flow_ratio` added; still Arachne only, still object layer count; raised walls print before the infill; needs newer base code |
| https://github.com/GeekDetour/BrickLayers (GPL-3.0), `bricklayers.py` v0.2.1-10-g6409588 | mature post-processor | changes finished G-code; its order "raised walls last" is the right idea |
| https://github.com/TengerTechnologies/Bricklayers (GPL-3.0) | simpler script | same |

**Pick:** no code copy. From #8181 and Nanashi: half a layer up, 1.5x flow at the bottom, 0.5x at the top, flow ratio. From GeekDetour: raised walls at the end of the layer, extra flow about 5 %. **The matching rule in 5.2 is our own.** GPL-3.0 code may be combined with AGPL-3.0 (section 13 of both); credit all three in the source comment anyway.

Patent notes (not legal advice):
- US5653925A (Stratasys 1995): expired.
- US11331848B2 (Addman, est. until 2040-06): its independent claim is about half-*width* beads at the ends. Not what we do.
- US11813789B2 (divisional, granted 2023-11-14, active): methods in which selected beads of the bottom and top layer are lower, by halving the material flow or doubling the speed. Close to the 0.5x/1.5x ends of a brick column.
- US20240217167A1: object with stepped bead heights, notice of allowance about 2026-11-20.

**Looked at again on 2026-12-28, before going public** (Google Patents, not legal advice): brick layers have no code in the program, only two hidden settings without a function. US20240217167A1 got its notice of allowance on 2026-11-20. EP4094924A1 (same inventor) counts as withdrawn since 2026-09-18. For smoother slopes both Autodesk patents are active and list only US members; OrcaSlicer publishes the same method. The part closest to their wording (`zaa_minimize_perimeter_height`) is 0 = off here, and smoother slopes as a whole are off by default. **Before brick layers get a function: look again.**

## 2. Why not the obvious ways

- **Polyline3 refactoring of #12736: never on this base.** It touches Point/Polyline/MultiPoint/ShortestPath/ExtrusionEntity and `_extrude`, all of which carry our own changes. It arrives by itself with a move to a 2.5/2.4+ base.
- **We already have what it is for.** `_extrude` asks a height field for nozzle Z and flow at every point: `GCode::LocalZGradient` (`GCode.cpp` 4318-4530). Speed limits, pressure advance, height tags, travels and wipes already follow it.

## 3. Step A: `PathHeights`, no change of G-code

### 3.1 Now [read]
`GCode.hpp` 717-724: `struct LocalZGradient; const LocalZGradient* m_local_z_gradient = nullptr; ... double m_gradient_wipe_z`.
Uses in `GCode.cpp`: 488/562 (wipe), 6919-6965 (set), 7938 (scarf), 7983, 8070, 8146, 8210, 8240, 8528-8577, 8699-8701, 8944, 9059-9080, 9146, 9253-9360, 9559 (travel).

### 3.2 Change
```cpp
// GCode.cpp, before LocalZGradient. Piece and PathInfo move here unchanged.
struct GCode::PathHeights {
    struct Piece { double t = 1., z = 0., flow_height = 0.; };
    struct PathInfo { /* as now */ };
    virtual ~PathHeights() = default;
    virtual bool   lower() const = 0;
    virtual bool   has_surface() const = 0;
    virtual double nozzle_z(const Point&) const = 0;
    virtual void   subdivide(const Point& a, const Point& b, std::vector<Piece>&) const = 0;
    virtual double start_flow(const Point&) const = 0;           // = flow_height(surface_at(p), p) of today
    virtual void   begin_path(const ExtrusionPath&) const {}     // role and width, for the contour
    virtual bool   affects(const ExtrusionPath&) const { return true; }
    PathInfo measure(const Polyline&, double nominal_height, double wipe_distance) const;  // body as now
    double   highest_z(Polyline, double distance) const;                                   // body as now
};
struct GCode::LocalZGradient final : GCode::PathHeights { /* rest as now */ };
```
- `m_local_z_gradient` becomes `const PathHeights*`. `measure()` keeps its text; only `this->flow_height(this->surface_at(front), unscale(front))` becomes `start_flow(front)`.
- `emit_local_z_pass_for_extruder` keeps its `std::optional<LocalZGradient>`.
- Call `begin_path(path)` before each `measure(path...)`: in `_extrude` and in the two pressure advance loops (8070, 8210).
- In `_extrude` after line 8528:
```cpp
if (gradient != nullptr && !gradient->affects(path)) {          // never true for Local-Z
    if (std::abs(m_writer.get_position().z() - m_nominal_z) > EPSILON && m_last_pos_defined && m_last_pos == path.first_point())
        m_writer.travel_to_z(gcode, m_nominal_z, "back to the layer");
    gradient = nullptr;
}
```
  `gradient_travel_z` stays `DBL_MAX` then, so `travel_to` uses `m_nominal_z`. Not affected paths keep their arcs (9146).
- Scarf (7938): replace `m_local_z_gradient == nullptr` by "null, or no path of the loop is affected". For Local-Z identical.
- `trolli/tools/slicecheck/surf_test.cpp` copies `struct GCode::LocalZGradient` out of the file: adapt its extract step to both structs.

Files: `GCode.hpp`, `GCode.cpp`. About 60 lines moved, 30 new.
**Gate:** `regress.sh` on all projects in `slicetest/ref40`: "same moves as 0.4.0" for every one. Do not continue before that.

## 4. Step B: Z anti-aliasing

### 4.1 What it does
On surfaces that face up, the nozzle follows the model inside the layer, from almost a whole layer down up to 0.05 mm above. The steps on flat slopes get smaller. Undersides do not change. A flat top between two layer heights gets its true height.

### 4.2 Slicing plane
`PrintObjectSlice.cpp` 50-73 now: `coordf_t slice_z = 0.5 * (lo + hi);`. Upstream (after #13766) lowers the plane so that the outline contains the whole slope of the layer:
```cpp
// i_layer == 0 keeps the middle; otherwise the smallest zaa_min_z of all regions that have zaa_enabled
coordf_t slice_z = i_layer == 0 || !zaa ? 0.5 * (lo + hi) : lo + std::min<coordf_t>(zaa_min_z, 0.5 * (hi - lo));
```
Take the regions from `print_object->all_regions()`. The `min(..., half height)` is ours: it stops a large value from slicing above the middle. Consequence, also upstream: **the outline of the whole object shifts slightly on every slope**, also undersides, also where only one part has the option on. Put it in the tooltip.

### 4.3 The height field `GCode::SurfaceContour : PathHeights`
Port of `contour_extrusion_path()`; everything around it is not needed.

Data, all created lazily in `process_layer` and kept in `GCode` (so nothing has to be copied in `copy_layers_from_shared_object`, `Print.cpp` 2359):
- per `PrintObject`: mesh = all `is_model_part()` volumes merged with `print_object.trafo_centered() * volume->get_matrix()` (same matrix as `PrintObjectSlice.cpp` 4540 and as the slicer itself), plus `AABBMesh` on it. `AABBMesh` keeps a pointer to the triangle set: both must live together. Clear at the end of the export.
- per `Layer`: `exposed = offset_ex(diff_ex(layer.lslices, layer.upper_layer ? layer.upper_layer->lslices : ExPolygons{}), scale_(0.5 * widest line + 0.05))` with bounding boxes. Rays are cast only there.

Per sample point (every 0.1 mm of a segment; role and width from `begin_path`):
```
top    = layer.print_z - slicing_parameters().object_print_z_min      // layer top in mesh coordinates
hit    = ray from (x, y, layer.slice_z) straight up
d      = slice_z + hit.distance() - top                                // 0 = surface at the top of the layer
walls, top infill:  max_up = min_z,  min_down = -(height - min_z)
ironing:            max_up = height, min_down = -(height + 0.1)
walls with a hit and d > min_down and 0 < angle_setting < slope:  d = max(min_down, d - width/2 * sin(slope))
no hit, or d < -height, or d > max_up + 0.03:  d = 0                   // not a top surface
d = clamp(d, min_down, max_up);  walls: d = min(d, 0)
nozzle z = m_nominal_z + d
```
`subdivide`: merge collinear samples as upstream; `t = 1` is always kept. `flow_height` of a piece = path height + mean of the two `d`; for ironing the unchanged path height. `lower()` returns true, so wipes are lifted by the existing `m_gradient_wipe_z`.
`affects(path)`: role is erTopSolidInfill, erIroning, erExternalPerimeter or erPerimeter, the path meets `exposed`, and at least one sample has |d| > EPSILON.

Differences to upstream, on purpose:
1. **Raft.** Upstream uses `print_z - slice_z`, which contains the raft height (`new_layers`: `hi + zmin`). By reading, every `d` is then below `-height` and becomes 0: the feature silently does nothing on a raft [assumed, not tested upstream]. `object_print_z_min` repairs that. The owner prints with rafts.
2. **Mesh from the model parts, not `raw_mesh()`.** Negative volumes and buried faces of overlapping parts otherwise give wrong heights. With more than one part use `query_ray_hits` and take the highest hit within the layer whose `normal().z() > 0`. With one part `query_ray_hit`; `normal().z() <= 0` counts as no hit.
3. The exposure mask, instead of rays for all lines.

Upstream repairs that must be in: `is_hit()` before `normal()` and rays only upwards (#13510), no path with < 2 points and the original corner points kept (#13508), +0.03 range tolerance (#13452), first layer keeps the middle plane (#13766).

### 4.4 Where the field is set
In `extrude_perimeters` (8307) and `extrude_infill` (8329), right after `apply_region_config(region_config)`:
if `region_config.zaa_enabled`, `m_layer` is an object layer with a `lower_layer`, `m_local_z_gradient == nullptr`, no spiral, and `exposed` is not empty: create a `SurfaceContour`, set the pointer, reset it with a `ScopeGuard`. At the end of the scope, if the nozzle is below `m_nominal_z`: retract + `travel_to_z(m_nominal_z)`, same three lines as "Local-Z leave gradient pass" (6997). Supports use `extrude_support` and are never touched.

### 4.5 Not in this version
- `zaa_dont_alternate_fill_direction`: later. Three small changes in `Fill/`, only looks.
- `ironing_expansion`: upstream has the key but never reads it. Never.
- A separate print step `posContouring`: not needed.

### 4.6 Known weak points
- The flat tip of the nozzle can touch the neighbouring line on the higher side of a slope. The angle option exists for that. Outer walls first may be better [assumed].
- Where the slope ends, Z can jump by up to one layer within 0.1 mm. Check with the script in 7.3, look at the printed edge.
- More, shorter moves. Only on exposed areas.

Size: about 230 lines `GCode.cpp`, 15 `PrintObjectSlice.cpp`, 10 `GCode.hpp`.

## 5. Step C: brick layers

### 5.1 What it does
Every second wall (inset 1, 3, ...) sits half a layer higher, so the joints between layers are staggered like bricks. The tests found in the research see most of the gain only with 5-10 % more flow in the raised walls. **With 2 walls, the usual setting in the test projects, only one wall can be raised.** Recommend 3 or more.

### 5.2 Marking, at the end of `PrintObject::make_perimeters()` (PrintObject.cpp 300, before `set_done(posPerimeters)`)
New in `ExtrusionLoop` (`ExtrusionEntity.hpp` ~412): `float raise = 0.f; float raised_flow_height = 0.f;`. The class uses the implicit copy and move, so `clone()` keeps them [read: no user-defined copy constructor in the part shown; let the compiler confirm].

Runs only if a region has `brick_layers`; parallel per layer.
1. **Candidates:** `ExtrusionLoop` with `inset_idx % 2 == 1`, all paths `erPerimeter` and of the same height. `inset_idx` is set for both generators: `PerimeterGenerator.cpp` 257 (classic, `loop.depth`) and 507-532 (Arachne). Open Arachne lines are never candidates.
2. **Match** candidates of layer L and L+1 (same region, same inset): bounding boxes first, then every vertex and segment midpoint of each loop at most `0.15 * line spacing` (~0.06 mm at 0.42 mm) from the other, both directions, with `AABBTreeLines::LinesDistancer<Line>`. One to one; ambiguous means no match. At 0.2 mm layers this accepts walls up to about 17 degrees from vertical. The value is an estimate: keep it as one named constant.
3. **Raise** only loops with a match **below and above**: `o = 0.5 * min(h_L, h_L+1)`, otherwise 0. So never on the bed or raft, over supports or bridges, or directly under a top surface.
4. **Flow:** `flow_height = h_L + o_L - o_(L-1 of the match)`. First raised loop 1.5 h, middle h, the loop above the last raised one 0.5 h at normal height. The plastic of every column stays exact, also with variable layer height.
5. **Skip** a layer (all `o` = 0, before 4) where the object prints more than one filament: the next tool would drive through raised walls.

Set `raise` and `raised_flow_height` only where they differ from the normal wall.

### 5.3 Printing
`GCode::ConstantHeight : PathHeights`: fixed nozzle Z and flow height, one piece per segment, `lower() == false`.

- `extrude_perimeters` gets a parameter `BrickPass { All, Normal, Raised }`, default `All`.
- **Normal:** skip loops with `raise > 0`. Loops with only `raised_flow_height > 0` print in their usual place with a `ConstantHeight` at `m_nominal_z`. Give `extrude_entity` a `region_perimeters` list **without** the raised loops: `extrude_loop` 7985 counts neighbouring walls to decide on "wipe before external loop" (on in the test projects), and a raised wall is not printed yet.
- **Raised:** in the loop over `instances_to_print` (from 7440), after all islands of the instance including ironing. Per object copy, not per layer, because each trip between objects can leave a string. For each `raise` value: `m_nominal_z = m_last_layer_z = layer z + raise`, retract, `travel_to_z`, `ConstantHeight`, loops of all islands. Afterwards restore `m_nominal_z`/`m_last_layer_z`, retract, and set `m_need_change_layer_lift_z = true` so that the next travel goes down at its end: the pattern of `descend` in `emit_local_z_pass_for_extruder` (6903 ff).
- `brick_layers_flow_ratio` multiplies `_mm3_per_mm` in `_extrude` where `raise > 0`, next to the scarf ratio (~8692). Put it in `ConstantHeight::flow_height` only if the height tag should show it; the plain factor is clearer.

Per-layer time is unchanged except for extra trips: one more round per object and layer.

### 5.4 Weak points
- Later travels on the same layer at normal height cross walls that are 0.1 mm higher. The U1 profiles have a 0.4 mm Z-hop, but short trips do not hop. `validate` warns if the Z-hop is smaller than half a layer.
- The outer wall prints without its inner neighbour. That is why only near-vertical walls take part.
- The 1.5x line must fit the nozzle: error if `1.5 * layer_height > nozzle_diameter`.
- Strength gain on the U1 is unknown until a tensile or bend test.

Size: about 140 lines `PrintObject.cpp`, 100 `GCode.cpp`, 5 `ExtrusionEntity.hpp`.

## 6. Settings and conflict guards

### 6.1 Keys (all `PrintRegionConfig`, so global, per object, part, modifier and height range)
| Key | Type, default, range | Page | Invalidates |
|---|---|---|---|
| `zaa_enabled` | bool, false | Quality, new group "Smoother slopes" after "Ironing" (Tab.cpp 2726) | posSlice |
| `zaa_min_z` | float, 0.05 mm, 0.01-0.2 | same | posSlice |
| `zaa_minimize_perimeter_height` | float, 35 degrees, 0-90 | same | G-code export only |
| `brick_layers` | bool, false | Strength > Walls (Tab.cpp 2781) | posPerimeters |
| `brick_layers_flow_ratio` | float, 1.0, 0.8-1.3 | same | G-code export only |

The `zaa_*` names are those of OrcaSlicer, so its projects load. Brick has own names because it behaves differently from the forks.

Places: `PrintConfig.hpp` 1131-1136, `PrintConfig.cpp` after `color_core_infill`, `Preset.cpp` print options (933/955), `Tab.cpp`, `ConfigManipulation::toggle_print_fff_options` (833: `toggle_line` for the sub-settings), `GUI_Factories.cpp` PART_CATEGORY_SETTINGS "Quality"/"Strength", `PrintObject::invalidate_state_by_config_options` (897 ff). Export-only keys must fall into the branch that invalidates just `psGCodeExport`: the one that ends at line 1277 (`bed_mesh_probe_distance`). **An unknown key invalidates all steps** (1286-1290) [read].
`Layer::is_perimeter_compatible` (Layer.cpp 218) must compare `brick_layers`, `zaa_enabled`, `zaa_min_z` and `zaa_minimize_perimeter_height`; otherwise two regions are merged and one setting is lost.

"Byte-identical with the option off": all moves. The settings list at the end of the file necessarily gets five new comment lines; `regress.sh` ignores comment lines already.

### 6.2 What counts as "in use"
A mix or gradient counts only if something **prints** with it: object, part, modifier, height range, painted faces, or one of the filament settings (walls, infill, support). A row in the list that nobody uses does not block. `dithering_local_z_mode` alone does not block either: it can be on in a profile without a mix.

libslic3r, `Print.cpp`:
```cpp
// first object that prints with a mix or gradient; nullptr if none
static const PrintObject* object_with_mix(const PrintObjectPtrs&, const MixedFilamentManager&, size_t num_physical);
```
over `object->all_regions()` (`wall_filament`, `sparse_infill_filament`, `solid_infill_filament`), `support_filament`, `support_interface_filament`, each with `MixedFilamentManager::is_mixed(id, num_physical)`, `num_physical = m_config.filament_colour.size()`. The spiral vase check (Print.cpp 1659-1665) already finds gradients in `all_regions()` this way, painted ones included [read: same loop; painted case to be confirmed by test 7.2].

### 6.3 `Print::validate` (Print.cpp, after the `color_core` check at 1625-1629): the real barrier
Works for GUI, command line, undo, and every way to load. The GUI already shows it as a red notification that leads to the setting, and blocks slicing (`Plater.cpp`, `push_validate_error_notification`).

| Condition | Text | Key |
|---|---|---|
| zaa + mix | "Smoother slopes and color mixing do not work together, because both change the height of the nozzle within a layer. Please switch off \"Smoother slopes\", or print without mixed filaments and gradients." | zaa_enabled |
| brick + mix | same with "Brick layers" | brick_layers |
| zaa + brick | "Smoother slopes and brick layers do not work together. Please switch one of the two off." | brick_layers |
| either + `spiral_mode` | "... does not work in spiral vase mode ..." | spiral_mode |
| brick + `color_core` | "Brick layers do not work with a solid body inside, because the body needs filament changes on most layers." | brick_layers |
| brick + `flush_into_objects` | purging would change the order of the walls | flush_into_objects |
| brick, 1.5 x layer height > nozzle | "The layer height is too large for brick layers: at most two thirds of the nozzle diameter." | layer_height |
| warning: brick, Z-hop < half layer | strings/scraping possible | z_hop |

The check is for the whole plate, not per object: Local-Z changes the order of all objects of a layer.
ZAA + `color_core` is allowed: rays only look at outside surfaces. Test it.

### 6.4 GUI: one function
`Plater::resolve_z_shift_conflict(ZShiftTrigger why) -> bool` (declare next to `has_incompatible_mixed_filament_in_use`, `Plater.hpp` 700). It
1. finds out whether `zaa_enabled` or `brick_layers` is on in the edited print preset, or in any object, part, height range or plate setting;
2. finds out whether a mix is in use: `ModelVolume::get_extruders()` (contains painting; as in 13695-13750) plus height ranges and the filament settings as in `PartPlate::get_extruders` (1842);
3. shows one `MessageDialog`.

| Trigger | Place | Behaviour |
|---|---|---|
| `SwitchOn` | `Tab::on_value_change` (Tab.cpp 1756), key `zaa_enabled`/`brick_layers`, value true; before the sync block at 2297 and `update()`. Covers object settings, `TabPrintModel::on_value_change` calls it | mix in use: OK dialog naming the first object; set the option back with `m_config_manipulation.apply` as at 1838. Same place for brick against ZAA |
| `SwitchOn`, filament settings | same function, `wall_filament`, `sparse_infill_filament`, `solid_infill_filament`, `support_filament`, `support_interface_filament` with id > physical count | as `AddMix`; on "no" set the old value back |
| `AddMix` | `Plater.cpp` 6558 (add mix, before `MixedFilamentDialog`), 2594 (before `MixedFilamentBatchDialog`), 3211/3229/3249 (old buttons) | "Brick layers is on. It does not work with color mixing." Buttons: **Switch off brick layers** / **Cancel**. Cancel adds nothing. `edit_mix` needs no guard, the row exists |
| `AssignMix` | `ObjectList::set_extruder_for_selected_items` (GUI_ObjectList.cpp 6183), before `take_snapshot`, id > physical count. All menus, shortcuts and canvas calls end here | same dialog |
| `PaintMix` | `GLGizmoMmuSegmentation.cpp`: new `pick_filament(idx)` instead of the assignments at 322, 606, 669, 701. In `init_extruders_data` (170) choose the first physical filament while a switch is on | keep the old colour, open the dialog with `wxGetApp().CallAfter`: **no modal window inside ImGui drawing** |
| `Loaded` | end of `Plater::load_project` (18172), via `CallAfter`; end of `Tab::select_preset` (5992) for `TYPE_PRINT`, only if no project is loading | "This project uses both ..." Buttons: **Switch off brick layers** / **Leave as it is**. The second changes nothing; slicing stays blocked by `validate` |

"Switch off" = `take_snapshot`, set both keys to false in the edited print preset through `Tab::load_config`, erase them from object, part, height range and plate settings, `plater->update()`. Never change filaments or paint automatically.

Do **not** put the check into `ConfigManipulation::update_print_fff_config`: it runs at every update, also before the model of a project is loaded, and would show dialogs at the wrong moment.
Remapping colours in the paint tool, undo and importing objects are not guarded by a dialog. `validate` catches them.

Size: about 45 lines `Print.cpp`, 170 GUI, 90 configuration.

## 7. Tests

### 7.1 Off = unchanged (after every step)
`slicetest/regress.sh <package> base f-one f-supp h-1wall h-3wall h-arachne h-off h-solid k-1wall k-3lay k-base k-benchy k-benchyp k-own k-x-flat k-x-lying k-x-plain mybenchies x-flat x-lying x-plain`. All must say "same moves as 0.4.0".

### 7.2 Guards, command line
`wp.sh slice <package> x-lying zaa_enabled=1` and `brick_layers=1` (check first that the override syntax takes effect): must fail with the text of 6.3. Same with a painted gradient, a gradient given by `wall_filament`, and `h-solid` + brick. A project with an unused mix row must slice.

### 7.3 New projects (made like `mk39.py`, single filament, no mix)
- **Z1** 40 mm dome, 10 and 30 degree wedge, a box 10.1 mm high, a box with a negative volume in its top, two overlapping parts; each with and without raft, classic and Arachne.
- **B1** 30 mm box with 2, 3, 4 walls; box with a window (local top and bridge); box on tree supports; a cone (must get no raised wall); variable layer height; two copies of one object; two objects in two filaments.

Script `trolli/tools/slicecheck/zshift.py` (read G-code, per layer):
- ZAA: nozzle never above layer top + 0.05 or below layer bottom + 0.05; first layer flat; Z at sample points of the wedge within 0.03 mm of the true plane where the clamp and the perimeter correction are inactive; largest dZ per mm; all lines outside slopes at nominal height; travels longer than 2 mm at the nominal height or above (shorter hops may stay low on purpose, `_extrude` 8541-8549).
- Brick: sum of extruded volume with and without the option differs < 0.5 % at flow ratio 1.0; no raised wall in the first layer, last layer, below the window's bridge, or on supports; raised walls come after the infill of the same object; no normal line at the same place and height as a raised one.
- Both: layer count in the header and in the preview unchanged (the preview uses the layer table when it is there, `GCodeViewer.cpp` 1044-1057 [read]); no warnings "z restore" in the log.
- Slicing time of the dome and of a Benchy against 0.4.0; ray casting runs in the single G-code stage. Expect little, measure it.

### 7.4 Window test rig
Each row of the table in 6.4 once, in both directions, plus project load, preset change, undo.

### 7.5 Prints for the owner
1. Dome 40 mm, with and without smoother slopes, 0.2 mm, one matte PLA. Look at rings, the edge of the slope, scratches.
2. Two upright test bars, 3 walls, without and with brick layers at flow 1.05, broken by hand or with a weight.

## 8. Interactions

| With | ZAA | Brick |
|---|---|---|
| Gradients, mixes, Local-Z | excluded | excluded |
| Solid body (`color_core`) | allowed, to test | excluded |
| Plain painted colours | allowed | layers with 2+ filaments in the object stay normal |
| Classic / Arachne | both | both; open Arachne lines are not raised |
| Tree supports | not touched | not raised where the wall starts on a support; trips across: see 5.4 |
| Raft | repaired against upstream | first object layer is never raised |
| Prime tower | no change, layer heights stay | no change; the raised round ends before the tool change |
| Scarf seam | off on affected walls | off on raised walls and walls with changed flow |
| Ironing | follows the slope | no change |
| Arc fitting | off on affected paths only | off on marked loops only |
| Variable layer height | works | works, offset follows the thinner layer |
| Fuzzy skin on all walls | works, looks unknown | walls no longer match, so no effect |
| Vase mode, by-object printing | vase excluded | vase excluded; by object works |

## 9. Order of work and stop points
1. Keys, guards, `validate`. Test 7.1, 7.2.
2. `PathHeights`. Test 7.1. **Stop if one move differs.**
3. ZAA, with `zshift.py`.
4. Brick, with `zshift.py`. If a check fails and there is no time, leave the brick keys out of the build. Do not ship a switch that does nothing.
5. One full build, window test, changelog: "experimental, not printed yet".

## 10. Open points for a checker
- Tolerance 0.15 x spacing: enough for Arachne's small changes from layer to layer? Count the matched loops on a plain box; expected all inner candidates.
- The 0.3.6 change "outer walls start and end on the inner wall" is probably the setting `wipe_before_external_loop`, handled in 5.3 [assumed]. If there is other code for it, the inner wall must not be a raised one that prints later.
- Command line overrides for the new keys.
- Filament shrinkage: `trafo_centered()` contains it (PrintApply.cpp 151). `layer.slice_z` is in the same coordinates. Test once with 99 %.
