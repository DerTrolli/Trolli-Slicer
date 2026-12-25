<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Work package "tops": top and bottom faces of gradients

Tree: `/var/home/trolli/Desktop/New Folder/orca-fork-build/step5` at 37c6f806b7, only read. All paths below are under `src/libslic3r` unless noted.
Marks: **[read]** in the source, **[measured]** in G-code or the photo, **[model]** calculated, **[assumed]**.
Nothing here has been built, sliced or printed. The table code (section 2.2) was compiled alone and agrees with the Python model.

## 0. Result in short

| | Item | Do it | Default |
|---|---|---|---|
| A | Layers of a face planned together (`gradient_face_layers`, `gradient_face_blend`) | now | off |
| B | No retraction between neighbouring lines of a face (`gradient_face_travel`) | now | off |
| C | Lines of one filament grouped into blocks | now, only while A is on | with A |
| D | Yellow top over magenta | in package "body" as `color_face_layers`; nothing to build here | - |
| E | Top layer split into 0.12 + 0.08 mm | later; most promising step after a print of A | - |
| F | Ironing sorted by filament | later | - |
| G | Narrower top lines | existing setting, advice only | - |

What the owner saw, and why:

- **Stripes, random look, jagged ends.** Each top line is pure at each place, and the place where it changes filament follows a golden-ratio number per line. That is the design of 0.3.3, not a fault. [read]
- **Crisscross.** The layers below do the same with another shift and at 90 degrees, and one 0.2 mm layer lets about 78 % of the colour below through. [read, measured]
- **Teardrops.** 57 to 194 retractions per 27 mm gradient top, 1 on a plain one. At each line start the nozzle stands still for about 50 ms while 1.5 mm of filament is pushed back. [measured]
- **Magenta through yellow.** The rim has only 1 to 4 yellow layers. [measured]

**The honest limit of A:** one filament per place removes stripes and crisscross, but puts a visible edge where the top layer changes filament. The model says 18 to 27 dE within 1 mm for cyan-magenta if that edge is bare. So the edge needs teeth (`gradient_face_blend`, 4 mm), and teeth need B, or the teardrops come back. A without the teeth and B is not an improvement for leaning gradients. For upright gradients there is no edge at all.

## 1. Measurements

### 1.1 Starts of top lines [measured] (`base.gcode` from keep-r40, z 27.05)
| Face | lines | retractions | left if only ways over 3 / 5 / 8 / 12 mm retract |
|---|---|---|---|
| plain cubes 0 and 2 | 96 | 1 | 1 / 1 / 1 / 1 |
| cube 1 | 161 | 107 | 82 / 69 / 51 / 28 |
| cube 3 (upright, dense) | 96 | 74 | 57 / 45 / 39 / 35 |
| cube 4 | 105 | 57 | 44 / 36 / 33 / 29 |
| cube 5 (leaning, dense) | 252 | 194 | 141 / 105 / 52 / 49 |

Plastic per mm is the same everywhere (0.0310), so there is no surplus in the G-code. The sequence is: wipe back 2 mm, retract, lift 0.4, travel, lower, `E1.5` at 30 mm/s standing still, then accelerate with 2000 mm/s2 (63 mm/s after 1 mm). B alone helps today's faces by about half; with A and C nearly all go.

### 1.2 How much shines through [measured on the photo, yellow over magenta]
Left of the magenta in the green channel behind 1 to 5 yellow layers of 0.2 mm: 0.84, 0.68, 0.53, 0.39, 0.26.
- Kubelka-Munk with scattering `12 / TD` per mm fits (rms 0.06). This is used below.
- Kromacut's hiding thickness of 0.1 x TD is too opaque here (0.2 fits), the ImageMap formula too transparent (about 0.38).
- Only yellow was measured. The same constant for cyan and magenta is **assumed**. Phone photo, no colour chart.
- Side note: `ShowThrough.hpp` uses 0.1, so its hints speak up too rarely. Do not change it on one photo.

### 1.3 Model: now against the proposal
Gray CMY set, 4 layers of 0.2 mm, lines 0.38 mm, blurred by 0.2 mm (eye and light spreading in the plastic; a guess between the sharp model and the photo). "Lines" = mean difference to the local mean colour, "jump" = largest extra colour change within 1 mm. CIEDE2000.

| Pair, 27 mm | | lines | colour off, mean / max | jump |
|---|---|---|---|---|
| C-M | now | 5.9 | 5.8 / 10.4 | 3.4 |
| | A, bare edges | 0.0 | 6.3 / 14.0 | 26.7 |
| | **A, blend 4 mm** | **0.8** | **5.6 / 12.0** | **8.6** |
| Y-C | now | 4.6 | 4.9 / 7.4 | 3.5 |
| | A, bare edges | 0.0 | 3.0 / 7.1 | 11.9 |
| | **A, blend 4 mm** | **0.6** | **2.9 / 7.4** | **6.5** |
| M-Y | now | 5.9 | 7.4 / 14.7 | 5.4 |
| | A, bare edges | 0.0 | 4.1 / 12.1 | 21.7 |
| | **A, blend 4 mm** | **0.8** | **3.4 / 9.9** | **12.4** |

Read it so: line structure falls to a seventh, the mean colour gets as good or better, but the run of the colour is less even than now (jump 3 to 5 -> 7 to 12). Whether the eye prefers that is **not known**. Hence off by default and one print to decide. Blend 8 mm was not better.

Upright gradients (top at one place of the gradient): no lines, no crisscross, no edge; the colour is one of about 5 to 9 steps, at most 14.6 dE off for C-M, 7.6 Y-C, 12.8 M-Y. Today it is a fine cross pattern of two colours with a mean 5 to 7 off.

Bambu Matte (TD 2 to 4): C-M and M-Y behave alike (biggest step 25), Y-C has a step of 42: too opaque. Such a pair keeps today's way (section 2.4).

## 2. Item A: layers of a face planned together

### 2.1 Sources
- OrcaSlicer-ImageMap (AGPL-3.0), branch main as of 2026-08-01, commit not obtained (API limit): https://raw.githubusercontent.com/sentientstardust-dev/OrcaSlicer-ImageMap/main/src/libslic3r/TextureMappingContoning.cpp and `.hpp`. "Contoning": stacks of filaments under the surface, chosen by colour and TD, fixed to the surface, for top and bottom faces. It proves the idea. Its `Fill.cpp` part is 812 kB and tied to its image data, so the principle is taken, not the file.
- Kromacut (AGPL-3.0), 62ba9ce56751f63b27b4ee82ccba084113497906, `src/lib/autoPaintModel.ts`, `src/lib/calibration.ts`: layers over each other by TD.
- Not useful for tops: OrcaSlicer-FullSpectrum cc152a84dd (walls), prusa-fdm-mixer (side views, no TD), FOrcaSlicer colour patches (thin shells).
- New here: Kubelka-Munk instead of their simple formulas (fits our photo), and the search for stacks that change rarely.

### 2.2 The table: new header `FaceStack.hpp`
Finished code: `/tmp/claude-1000/s/127075739499/scratchpad/plans/tops-code/FaceStack.hpp` (copy it, the folder is temporary). Plain C++17, no other header of ours. `try_table.cpp` beside it prints the tables; compiled with g++ 16, no warnings, same tables as the Python model.

`make_table(srgb_a, td_a, srgb_b, td_b, height, layers, printed_share)` gives for 101 places from filament a to b which filament each depth prints (bit d, 0 = visible layer). It minimises the squared colour error, averaged over weaker and stronger scattering (0.6, 1, 1.8), plus a price of 4 for each layer that changes. Below 3 % and above 97 % it is pure. 3 ms per pair with 4 layers, 17 ms with 6.

When it goes into the tree: `ShowThrough.hpp` has `to_lab`, `delta_e` (CIEDE2000) and `parse_colour`; use them and drop the copies. `parse_colour` returns linear light, so `plastic()` then takes linear values and must not call `linear()` again.

Fixtures for `tests/libslic3r/test_face_stack.cpp` (top layer first, height 0.2, gray set C #08ABFB 5.5, M #D93B90 5.5, Y #F9ED3D 9.5):
```
C-M: 0.00 CCCC, 0.10 CMCC, 0.50 MCCC, 0.76 MCMC, 0.91 MMMC, 0.98 MMMM                                     step 28.5
Y-C: 0.00 YYYY, 0.06 YYCY, 0.17 YCYY, 0.44 YCCY, 0.64 CYYY, 0.77 CYYC, 0.82 CYCC, 0.91 CCYC, 0.97 CCCC   step 13.4
M-Y: 0.00 MMMM, 0.06 MYMM, 0.17 MYYM, 0.22 MYYY, 0.52 YMYY, 0.82 YYMY, 0.89 YYYM, 0.95 YYYY              step 23.6
Matte Y-C (#F7D959 4, #0078BF 2): step 42.0
```
Allow +-0.01 for the places. More tests: pure ends; td 0 gives an invalid table; `second()` clamps; 6 layers fit in the bits.

A-B and B-A do not give exact mirror images. Always make the table with the smaller filament number first and ask with `1 - seen` if the segment runs the other way.

### 2.3 Where the values come from
`Print::gradient_transmission_distances()` has the TDs. The **colours** are new for slicing, and `filament_colour` stands in the list of keys that do not touch the print (`Print.cpp:600`) [read]. So a changed colour would leave old tops. Do as with the TDs (`PrintApply.cpp:1517-1523`), right after that block:
```cpp
    // Trolli Slicer: the stacks of the faces follow the colors as well
    if (physical_filament_colors != m_gradient_colors) {
        for (PrintObject *object : m_objects)
            for (size_t i = 0; i < object->num_printing_regions(); ++i)
                if (object->has_gradient_filaments() && object->printing_region(i).config().gradient_face_layers.value > 0) {
                    update_apply_status(object->invalidate_step(posInfill));
                    break;
                }
        m_gradient_colors = physical_filament_colors;
    }
```
with `std::vector<std::string> m_gradient_colors;` and a getter beside `m_gradient_transmission_distances` (`Print.hpp:987, 1126`). `physical_filament_colors` is moved nowhere before this point [read]. `PrintObject::invalidate_step(posInfill)` also drops ironing, `psWipeTower` and the G-code, and leaves the Local-Z plan and `m_gradient_courses` in place (only `posSlice` clears them) [read].

Tables: `PrintObject` member `std::map<std::pair<unsigned, unsigned>, FaceStack::Table> m_face_stacks`, filled in `PrintObject::infill()` (`PrintObject.cpp:548`) before `tbb::parallel_for`, for the neighbouring stops of all courses, with the largest `gradient_face_layers` of the regions and `config().layer_height`. Read-only in the loop. Regions with fewer layers than the largest: make the map key include the layer count. With variable layer height the table is a little off; accept that.

### 2.4 Choosing the filament: `Fill/Fill.cpp`
Now [read], in `mix_gradient_infill()`:
```cpp
        const double rare = outer ? 0. : 0.12;
        const double shortest = layer.id() == 0 || role == erInternalInfill ? 3. : outer ? 1. : 2.;
        append(entities, split_gradient_face(*face, it->second, layer_idx, layer.slice_z, shortest,
                                             outer ? 0. : MixedGradient::layer_threshold(layer_idx), role == erInternalInfill, rare));
```
Change: if `config.gradient_face_layers > 0` and the role is `erTopSolidInfill`, `erBottomSurface` or `erSolidInfill`, pass a `const FaceDepth*`; otherwise `nullptr`, and every line of the old code runs as before. Sparse infill and bridges never get it.

`FaceDepth`, built once per region and layer:
```cpp
// Which visible face lies over (or under) a place, and how deep below it this layer is.
struct FaceDepth {
    struct Face { int depth; double slice_z; size_t layer_idx; ExPolygons area; std::vector<BoundingBox> boxes; };
    std::vector<Face> faces; // by depth, at the same depth the top face first
    const Face* at(const Point &p) const; // the first one that contains p, else nullptr
};
```
- For d = 0 to N-1: layer id + d, every region whose `infill_filament_of(config, erSolidInfill)` is the same gradient, `slices` of type `stTop`; then layer id - d with `stBottom`. Never go below the first object layer; mind the raft offset that `layer_idx` already takes off.
- Use `region.slices`, not `fill_surfaces`: `fill_surfaces` stop at the walls, and `top_surface_density` or shell changes alter them. `make_fills` already reads another layer in this parallel loop (`solid_under_top`, l.1415), and no `make_fills` writes `slices` [read].
- For d > 0 run `opening_ex(area, scaled(0.5))`: the narrow rings on slopes keep today's way. Without that every slope would break into short pieces.
- `stBottomBridge` does not count as a face.
- A thin plate can have both faces near: the smaller depth wins, top before bottom.

In `split_gradient_face()` the choice for a straight stretch is `MixedGradient::cut_line(...)`. With `FaceDepth` instead:
```cpp
    // One filament for all lines at the same place of the gradient, by the depth under the face.
    const auto planned = [&](const Vec2d &p, long number) -> unsigned int { // 0: today's way
        const FaceDepth::Face *face = depth->at(scaled<coord_t>(p));
        if (face == nullptr)
            return 0;
        const GradientCourse &course = lines[line_at(p, face->layer_idx)].course;
        const double          s      = course.s_at(p.x(), p.y(), face->slice_z);   // the place of the FACE, not of this layer
        const long            k      = course.segment_at(s);
        double                seen   = course.seen_to(s, k);
        const FaceStack::Table *table = tables.find(course.from(k), course.to(k));
        if (table == nullptr || !table->valid() || table->biggest_step > 35.)
            return 0;
        if (seen >= FaceStack::PURE && seen <= 1. - FaceStack::PURE && face->depth == 0)
            seen = std::clamp(seen + tooth(course, number), FaceStack::PURE, 1. - FaceStack::PURE);
        return table->second_of(seen, face->depth, course.from(k) > course.to(k)) ? course.to(k) : course.from(k);
    };
```
- `second_of(seen, depth, swapped)`: `swapped ? !second(1 - seen, depth) : second(seen, depth)`.
- `line_at` needs the layer index as an argument (areas of the face's layer). Keep the old call for the old way.
- Look at the stretch every 0.25 mm; where two neighbours differ, halve 5 times (0.01 mm). Then join pieces shorter than `shortest` with the piece before, as `cut_line` does. Where `planned` returns 0, run the old `cut_line` for that part.
- Curves, links and lines without a number keep "stay in the filament they come from" [read]; a gap fill takes `planned` at its first point.
- `rare` and `shift` are not used in planned parts. A single line cannot stand alone there.

**Teeth** (`gradient_face_blend` = w mm):
```cpp
    // Only the visible layer, and only where the gradient runs across it.
    const auto tooth = [w](const GradientCourse &course, long number) {
        static constexpr double T[4] = {-3., 1., -1., 3.};
        const double per_mm = std::hypot(course.dir[0], course.dir[1]) * course.segments() / course.length_mm; // s per mm on the face
        return T[MixedGradient::floor_mod(number, 4)] / 8. * std::min(w * per_mm, 0.5);
    };
```
An upright gradient has `per_mm` = 0, so it never gets stripes. On a 45 degree cube `per_mm` is smaller by itself and the teeth stay w mm long on the face. `floor_mod(long, long)` is in `MixedGradient.hpp:32` [read].

If `1 / per_mm` (length of one segment on the face) is below 4 mm, use today's way: bands would be shorter than what prints well (0.2 to 0.3 mm in the model at 3 mm).

### 2.5 Item C: blocks
Now one collection per filament keeps the order of the face (`no_sort` is copied, and `extrude_infill` prints `no_sort` collections in order) [read]. A filament with two bands would jump between them on every line. Model for a 27 mm face, layer below the top: **376 retractions and 4.8 m of travel without blocks, 13 and 0.4 m with them.** So this belongs to A.

While `depth != nullptr`, `part(filament)` opens a new collection unless the piece touches the last piece of an existing block of that filament: line number differs by at most 1 and the ranges along the line overlap (tolerance 0.3 mm). Return all blocks. `chain_and_reorder_extrusion_entities()` in `GCode::extrude_infill()` (l.8329) then orders the blocks. Inside a block the order stays monotonic. Keep the pieces of a line that goes on (`goes_on`) in one block.

### 2.6 Options
Both in `PrintRegionConfig` (global, object, part, modifier, height range), page Strength, group "Top/bottom shells", after `bottom_color_penetration_layers`:
- `gradient_face_layers`, coInt, 0, range 0 to 6. 4 is the useful value with 5 shell layers: the lowest shell layer over sparse infill is a bridge in one filament [measured].
- `gradient_face_blend`, coFloat, 4, range 0 to 20 mm. Without effect while the first is 0.

Places, modelled on `color_core_shell_layers`: `PrintConfig.hpp:1145` (after `top_color_penetration_layers`), `PrintConfig.cpp:6259`, `Preset.cpp:931`, `src/slic3r/GUI/Tab.cpp:2794`, `src/slic3r/GUI/GUI_Factories.cpp:155`, `ConfigManipulation.cpp:833` (`toggle_line("gradient_face_blend", config->opt_int("gradient_face_layers") > 0)`), `PrintObject.cpp:1165` group with `top_surface_density` -> `posInfill`.

### 2.7 Together with other things
- **Local-Z / walls:** unchanged. Infill of gradients prints beside the passes; only its `filament_override` differs. The one wall around a top (`only_one_wall_top`) stays a Local-Z wall and keeps showing its upper pass.
- **Tool changes / tower:** `ToolOrdering.cpp:328, 841` and `Print.cpp` (l.148) read `filament_override`, so all planning follows [read]. Upright gradients need one filament instead of two in each planned layer; leaning ones the same filaments as now. Never more [expected, check it].
- **Body (`color_core`):** its regions have a plain filament and are not in `gradient_courses()`; add `ColorCore::is_body` as a guard. With a body, the colours over it may be fewer than N: the model then assumes gradient colour below, not white. The table stays usable, the colour gets lighter.
- **`color_face_layers` (package "body"):** independent; it makes more solid layers of a plain face.
- **Classic / Arachne:** only infill is touched. **Tree supports:** not touched. A bottom face on support follows the plan as well.
- **Brick layers / Z anti-aliasing (package "zshift"):** if either changes the height of top lines, the stack assumption is off; no crash.
- **Order of 90 degrees:** keep it. With one filament per place the cross direction cannot be seen, and it holds the layers together. "Same direction for all layers" is therefore not needed.
- **Bottoms:** the same table seen from below. The first layer is 0.25 mm and pressed on the bed; pieces stay at least 3 mm there.
- **First layer of colour under support or raft:** no change.

## 3. Item B: no retraction on short ways inside a gradient face

`gradient_face_travel`, coFloat, `PrintRegionConfig`, 0 (off) to 10 mm; 5 is recommended with blend 4. Independent of A.

Now [read], `GCode.cpp:9689`:
```cpp
    if (travel.length() < scale_(EXTRUDER_CONFIG(retraction_minimum_travel))) {
```
Add before it:
```cpp
    // Trolli Slicer: from one line of a gradient face to the next one in the same filament
    if (m_face_travel > 0. && travel.length() < m_face_travel && this->way_stays_on(travel))
        return false;
```
`double m_face_travel { 0. };` in `GCode.hpp`. In `extrude_infill()` (l.8329), inside `if (eec)`, with `m_face_travel = scale_(region_config.gradient_face_travel)`, when `!ironing && eec->filament_override != 0` and the role is top, bottom or solid infill: leave 0 for the first entity, set it before the second, back to 0 after the loop (a small guard object, because `extrude_entity` can throw). So ways to and from the face, tool changes and walls keep their retraction.

`way_stays_on`: the straight way must lie inside one island of `m_layer->lslices`, box test first. `travel` is in object coordinates here; the plate shift is only added later to `clipped_travel` [read]. Without this test the nozzle could ooze across a hole.

Reason for the original limit: a nozzle that travels without retraction oozes. Up to 5 mm at 500 mm/s takes about 10 to 20 ms with acceleration. The way crosses fresh lines of the other colour, so a faint smear is possible [assumed]. The present 1 mm stays for everything else.

Model, leaning 27 mm face, top layer with A and blend 4 mm: 184 retractions with the 1 mm limit, **11 with 5 mm**. The second layer: 13 -> 9. Without teeth: 6.

Invalidation: G-code only. Add the key in `PrintObject::invalidate_state_by_config_options` to the group with `top_surface_speed` at l.1273 that calls `m_print->invalidate_step(psGCodeExport)` [read]. A key that is in no group invalidates everything.

Not proven, so not proposed: pushing filament back while moving, less extra push, slower first millimetre. Pressure advance and the restart amount are printer settings; the plain tops show they are fine.

## 4. Item D: yellow top over magenta
[measured] Yellow under the top layer starts 0.8, 1.6 to 2, 2.4, 3.2 mm inside the edge, because `segmentation_top_and_bottom_layers()` takes 0.8 mm more off per layer (`MultiMaterialSegmentation.cpp:1412, 1432`).

Package "body" (`/tmp/claude-1000/s/127075739499/scratchpad/plans/body.md`, section 5) has exactly this as `color_face_layers`. **Build it there, not twice.** Numbers for its tooltip and advice, yellow (TD 9.5) over magenta [model, one layer checked with the photo: 3.3 dE]:

| yellow layers of 0.2 mm | 1 | 3 | 5 | 8 | 10 | 12 |
|---|---|---|---|---|---|---|
| dE to pure yellow | 35 | 16 | 9.5 | 5.3 | 3.8 | 2.9 |

So "about 8 layers hide magenta under yellow" is a little optimistic: 8 make it faint, 12 hide it. A white body behind 3 yellow layers gives 2.0. **White body is the better and cheaper answer**, more layers the one without a fourth filament.

## 5. Later

**E, thin top layer.** 0.12 below and 0.08 on top, over three normal layers. [model] Biggest step 28.5 -> 7.4 (C-M), 13 -> 8.7 (Y-C), 24 -> 12.1 (M-Y), colour off 2 instead of 4 to 6. This is the real cure for the edge in 0. How it could work: the top infill becomes two collections with their own height and plastic per mm, the lower one goes into the lower Local-Z pass (`emit_local_z_pass_for_extruder`, `GCode.cpp:6898`, already prints infill). It must also be known in `collect_local_z_wipe_tower_toolchanges` (`Print.cpp:271`, now `local_z_infill_enabled && !plan.gradient`) and in `ToolOrdering`, or the tower and the G-code disagree. Up to 2 more tool changes in such layers. Too risky for one night, and only worth it if the print of A shows edges. Thinner layers for the entire object are no way out: the tower needs the same heights for all objects.

**F, ironing.** One filament irons all colours: 4717 mm at 30 mm/s, about 160 s per cube, with its own plastic (E 0.0012/mm) [measured]. That smears. Sorting the ironing lines by the filament below is possible with the function of 2.4 (d = 0, no teeth), but needs one more tool visit per colour after the face, and the tower plan. Until then: leave ironing off for gradients.

**G, narrower top lines.** `top_surface_line_width` 0.42 -> 0.32: finer stripes with today's way, about 30 % more lines and starts. Exists already. Worth one test cube, no code.

## 6. Never, and why
- Port the entire contoning of ImageMap: 812 kB `Fill.cpp`, tied to its own image data.
- Same line direction in all layers: hides the cross pattern, but the grooves add up and the face gets weak; A removes the pattern itself.
- Another random pattern instead of the golden ratio: same stripes, same retractions.
- A replacement of today's way: it stays for unknown TDs, opaque pairs, narrow rings and short segments.

## 7. Cost
- Plastic: the same. Tool changes: the same or fewer. Time: slightly less with A + B (fewer retractions, about 0.2 s each [assumed]).
- Slicing: under 0.1 s for tables; `FaceDepth` needs up to 2N unions per region and layer, only for regions with a gradient. Measure with the Benchys.
- Work: A with C about 350 lines and 100 lines of tests, B about 40 lines.

## 8. Tests
1. **Everything off:** `base`, `x-lying`, `x-plain`, `x-flat`, `mybenchies` against keep-r40. The G-code must be byte-identical except for the new keys in the settings block at the end and the date line.
2. Unit tests of 2.2; the old `test_mixed_gradient.cpp` must stay unchanged and pass.
3. **A = 4, blend 4, B = 5,** same files:
   - plastic per layer within 0.1 %, tool changes per layer never more than before;
   - planned against printed tower changes: no mismatch warning in the log;
   - `lines.py`: retractions of cube 5 from 194 to below 30, cube 3 from 74 to below 5;
   - stack check (as `under.py`): at 200 random places per face the 4 filaments from the top must equal the table;
   - upright faces: exactly one filament per layer inside the walls.
4. A = 4 with a body, with Arachne, with supports under a bottom face, with a raft, with variable layer height, on a 0.8 mm thin plate: no crash, `body2.py` clean.
5. Change a filament colour in the window: infill must be calculated again when A is on, and not when it is off.
6. **Print:** two sets of the leaning and the upright cube (only the upper 5 mm are needed), today's way against A 4 / blend 4 / B 5. If edges show, build E; if smears show, B back to 3. A wedge of 1 to 6 layers of cyan over magenta and magenta over cyan would settle the scattering constant.

## 9. Order for tonight
1. B (small, helps today's faces too). 2. `FaceStack.hpp` with tests. 3. Options and colour invalidation. 4. `FaceDepth`, choice, blocks. 5. Tests 1 to 5. If step 4 is not clean by the deadline, ship B alone; A must not go out without C and the teeth.

## 10. Files made here
`/tmp/claude-1000/s/127075739499/scratchpad/plans/tops-code/`: `FaceStack.hpp`, `try_table.cpp`, `km.py`, `model.py`, `look.py` (table in 1.3), `pieces.py`, `pieces_blocks.py` (retractions), `price.py`. Measuring scripts `lines.py`, `under.py`, `trav.py`: `/tmp/claude-1000/s/127075739499/scratchpad/tops/`.
