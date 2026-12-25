<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Work package "speed": fewer tool changes and small optimizations

Base: `step5` (0.4.0). Nothing in the tree was changed. Tags: **[measured]** counted in existing G-code or in a run, **[read]** seen in the source, **[assumed]** neither.

Files beside this plan (same folder):
- `speed-MixedGradient.patch`: finished change of `MixedGradient.hpp` for item 1; `git apply --check` passes on step5.
- `speed-rank-check.cpp`: the check program for it (needs the old header in `a/`, the new one in `b/`).

Upstream diffs already downloaded: `/tmp/claude-1000/s/127075739499/scratchpad/speed/up/`.

## Decisions at a glance

| # | Item | Decision | Gain on the owner's plates |
|---|---|---|---|
| 1 | Three instead of four tool changes | **switch, off** | −22 to −25 % changes, about −31 / −44 min |
| 2 | Tower passes in parallel | **now** | about 1 s of 35 s slicing |
| 3 | Faster ray casts for seams (part of 17335) | **now** | part of 4.5 s |
| 4 | Skip clipping when boxes are apart (safe half) | **now** | part of about 9 s, must be measured |
| 5 | `append` without a new allocation | **now** | small; large models with many pieces |
| 6 | Gradient pictures meet the pure filament | **now** (pictures only) | no G-code change |
| 7 | Copies with a fixed mix keep thin passes | **now** (repair) | none with the owner's settings |
| 8 | Infill with its own filament stays out of wall passes (1369) | **now** (repair) | none with the owner's settings |
| 9 | Nearest wall group first (1156) | switch, off, only if time is left | about 0 |
| 10 | Lower passes: objects in a shorter round | later | under 30 s per print |
| 11 | Real moves for Polygon/Polyline (15985, second half) | later | unknown |
| 12 | Infill/support order (16492) | later | changes almost every G-code |
| 13 | Stricter `tool_change_lifts` | later, with other printers | none on the U1 |
| 14 | `beside()` skip | never for now | not visible in the profile |
| 15 | Conflict check part of 17335 | never for now | 0.05 to 0.1 s |
| 16 | Three changes for upright gradients only | never | **0** |

Order of work: 5, 3, 2, 4 (each must leave the G-code identical), then 7, 8, 6, then 1, then 9. Items 2 and 1 touch the same function in `Print.cpp`: do 2 first.

---

## 1. Three instead of four tool changes per layer (experimental switch)

### Why there are four today [read]
`cut_at()` lets the lower filament alternate from segment to segment, so that a filament shared by two segments stays in the same pass. In a circle or repeat of three filaments every filament is then "lower" somewhere: two rounds over three tools, minus the shared tool, is four changes.

### Idea
On the whole plate the filament with the **lower number** of a pair is always the lower one. The highest number is then never needed in a lower pass:

`L(1) L(2) | F(2) F(3) F(1)` then the next layer starts with 1. Three changes. Four filaments: 5 instead of 6. Two filaments: no gain.

### Simulation on existing G-code [measured, not sliced]

| plate | now | with rank | saved |
|---|---|---|---|
| base (6 cubes, 135 layers) | 540 | 404 to 405 | 135 (25 %) |
| mybenchies (240 layers) | 925 | 719 to 720 | 205 (22 %) |
| x-lying | 541 | 404 to 405 | 136 |
| x-flat | 72 | 62 to 64 | 8 |

Cost of one change [measured from the G-code]: base 0.041 g and 14 to 15 s; mybenchies 0.031 g and 13 s; x-lying 0.075 g and 17.5 s. History agrees: 0.3.8 to 0.3.9 was 15.4 s per change.

Estimated result: base 5h18 to about 4h46, 74.0 to about 68.5 g; mybenchies 9h40 to about 8h55, 77.4 to about 71 g. **Estimates** until sliced: the depth of the tower follows the layer with the most changes above it.

### Two results that correct TODO.md
- "First for upright gradients" saves **0** on both plates. In base only 2 of 6 cubes are upright, all four Benchies are tilted, and one tilted object keeps the fourth change for the whole plate. A single upright gradient already has 2 changes.
- TODO.md lists "fixed filament rank for ALL gradients" under *Looked at and not taken* (wall stop and height step in tilted gradients). **That drawback is real and this switch has it.** It is the only version that saves anything, therefore only as an experimental switch, off, until printed next to the normal one. The owner should know this was turned down once.
- Changing only the order, without the rank: base 538 (nothing), mybenchies 898 (3 %). Not worth it.

### What can look worse
1. **Wall stop and height step** at the filament with the middle number, once per colour cycle. About 3.33 instead of 3 line ends per stop (+11 %), hidden by `end_inside`.
2. The highest number is always on top, the lowest always below. Possible slight hue shift against today, where this alternates.
3. Thin ends (0.04 mm) of the lower pass now belong to the same filament everywhere.

No change for: infill, supports, closed body (`color_core`), Arachne or classic walls. They print in the full-height round, after all lower passes [read]. The first layer is not split. Fixed mixes keep the old order.

### Step A: `src/libslic3r/MixedGradient.hpp`
Apply `speed-MixedGradient.patch`. Contents:
- `GradientCourse`: `bool ranked = false`, `to_is_lower(k)`, `stop_is_lower(stop)`.
- `cut_at()`: `to_first = course.to_is_lower(k)`.
- `pure_strip_is_lower()`: `return course.stop_is_lower(stop)`.
- `PassSurface`: stores `ranked` and the filament numbers (also in `operator==`), and `ends_in_upper_pass(k)`. The filament with the middle number is lower on one side of its stop and upper on the other. Where it is pure it prints whole in the **upper** pass, so `upper_floor()` must be 0 there also where the lower share is near 1, and `append_upper_steps()` must report that step. Without this the line gets the flow of 0.04 instead of 0.2 mm.

**Checked** with `speed-rank-check.cpp` on the server (2 to 4 filaments, circle/repeat, all orders, 4 angles, 3 lengths, with and without TD strengths):
- switch off: 8,914,236 values compared with the old header, **0 different**
- switch on: 8,540,538 points, **0 wrong** (both passes add up to the layer, share correct); 430,671 height steps, **0 unreported**; never more than N−1 filaments in the lower pass.

### Step B: `src/libslic3r/PrintObjectSlice.cpp`, about line 4707
After `course.strengths = MixedGradient::strengths_of(tds);`
```cpp
course.ranked = bool_from_full_config(print->full_print_config(), "gradient_fewer_tool_changes", print->config().gradient_fewer_tool_changes.value);
```
`add_tilted` and the upright branch need no change. Pure "mixed" strips go into `whole_parts`, as wanted.

### Step C: the order, one helper for planner and export
`src/libslic3r/LocalZOrderOptimizer.hpp`:
```cpp
// Experimental "fewer tool changes": the lower passes go from the lowest filament number to the highest, the infill round
// starts with the tool that is loaded, then goes from the highest to the lowest, with which the next layer begins.
inline int lowest_ready(const std::vector<unsigned int> &ready)
{ return ready.empty() ? -1 : int(*std::min_element(ready.begin(), ready.end())); }

inline std::vector<unsigned int> ranked_infill_round(std::vector<unsigned int> extruders, unsigned int loaded)
{
    std::sort(extruders.begin(), extruders.end(), std::greater<unsigned int>());
    auto it = std::find(extruders.begin(), extruders.end(), loaded);
    if (it != extruders.end())
        std::rotate(extruders.begin(), it, it + 1);
    return extruders;
}
```
(`#include <functional>`.) The lower passes must go **upwards**: then the thin end of a low number is printed before the 0.16 mm high start of the middle one, and the nozzle does not scrape through it.

Use the ranked order in a layer only if the option is on, there is at least one pass left for the scheduler, **all** of them have `plan->gradient`, and the dependency mode is used. Otherwise the old order.

`Print.cpp`
- `collect_local_z_wipe_tower_toolchanges()` (178): new output parameter `bool &ranked_round`, set to that condition. The result list alone is not enough: it is empty if the only lower pass uses the loaded tool.
- `choose_ready_extruder` (about 397): if ranked, `return LocalZOrderOptimizer::lowest_ready(ready_extruders);` before the "active tool first" rule.
- 3451: `nominal_layer_extruders = ranked_round ? ranked_infill_round(layer_tools.extruders, current_extruder_id) : rotate_extruders_to_start_with(...)`.
- On the fallback paths (deadlock, no progress) set `ranked_round = false`.

`GCode.cpp`
- `choose_ready_extruder` (about 7165): the same line.
- 7328: if ranked, `layer_extruders = ranked_infill_round(layer_extruders, unsigned(nominal_layer_start_extruder));` instead of the rotation.
- When the scheduler falls back to `emit_local_z_legacy`: ranked false as well.

Do **not** let full-height walls start before all lower passes of the plate are done. That would allow further savings, but the nozzle would scrape up to 0.16 mm deep.

### Step D: the option
`gradient_fewer_tool_changes`, bool, default `false`, whole print. Register it next to `dithering_local_z_infill` in every place:
`PrintConfig.hpp` 1489; `PrintConfig.cpp` 4627; `Preset.cpp` 993; `PresetBundle.cpp` 231; `PrintApply.cpp` 1301, 1317, 1333; `GUI_App.cpp` 7137; `Tab.cpp` 2308 and 3046; `ConfigManipulation.cpp` 856 (`toggle_line`, visible with "Subdivide Mix Layer").

Invalidation: `Print.cpp` 750, in the branch that ends with `osteps.emplace_back(posSlice)` (this re-slices all objects), and `PrintObject.cpp` 986. Not the branch at 841, which only redoes the tower.

### Tests
1. Option off: `regress.sh` on x-plain f-supp e-support base x-lying k-base: same moves as ref40.
2. Unit tests: port the checks of `speed-rank-check.cpp` to `test_mixed_gradient.cpp`; `lowest_ready` and `ranked_infill_round` to `test_local_z_order_optimizer.cpp`.
3. Option on: base and mybenchies. Expect about 404 and 720 changes. The log must have no `sequence mismatch`, `reserve exhausted`, `falling back`. Plastic of the object within 0.5 % of before.
4. Option on, plus: e-support (tree supports), k-base (closed body), a plate with a gradient and a fixed mix, print by object, no prime tower.
5. Print: one tilted cube with and without, side by side. Look at the wall at the filament with the middle number.

Size: about 60 lines in the patch, about 90 more. Risk: medium. Planner and export must agree; look only known after a print.

---

## 2. Tower passes in parallel (now, identical G-code)
Source: Snapmaker/OrcaSlicer `release_2.5.0`, commit `c264cb9a3` (AGPL-3.0), file `sm_c264cb9a3.patch`. It cannot be applied directly: our function takes `layer_extruders` as well.

1. Split `collect_local_z_wipe_tower_toolchanges()` (`Print.cpp` 178):
   - `collect_local_z_wipe_tower_passes(print, layers)`: the loop up to and including `layer_has_local_z_extrusions`. Reads geometry only. Returns **all** pass_refs, including empty ones.
   - the rest: `take_passes_for_infill_round`, drop empty ones, sort, schedule. Stays in order, because it depends on the loaded tool and `layer_tools.extruders`.
2. In `_make_wipe_tower()` before the loop at 3424 fill `std::vector<std::vector<LocalZWipeTowerPassRef>>` with `tbb::parallel_for` (block of 8), only for heights the loop will visit (see the upstream patch), `throw_if_canceled()` before and after.
3. With `ORCA_LOCAL_Z_VALIDATE` set, compute again in order and compare.

Gain: this stage is about 1.2 s for mybenchies and serial today [measured]; about 0.4 s with 3 threads [assumed]. Test: identical G-code on all regress projects, two runs each. Size: 60 lines. Risk: low.

## 3. Faster first-hit ray casts (now, identical G-code)
Source: OrcaSlicer PR 17335, merged 2026-11-21 as `1174b39` (AGPL-3.0). **Take only the part in `AABBTreeIndirect.hpp`**: `ray_box_intersect_invdir_signs`, `intersect_ray_first_hit_signs`, `intersect_ray_first_hit_dispatch`, and the call in `intersect_ray_first_hit()` (ours: 395 to 440 and 745).

- We have the older libigl: write `igl::Hit` instead of `igl::Hit<float>`. Add `#include <iterator>` and `<limits>`.
- Same search order as before, without recursion and unpredictable branches. Upstream reports identical output.
- Port their test in `test_aabbindirect.cpp` too: it keeps the old search as a reference.

Why: 4.5 s of 33 to 37 s of mybenchies are these ray casts (seam visibility), 9.3 s on a busy machine [measured]. The gain of this part alone is not published; upstream names 9.3 % for the whole PR.

Not from this PR tonight: slicing several objects at once and seams of up to four objects at once. Reviewers note shared caches of objects without protection and more memory. Best with the move to Snapmaker Orca 2.5.

Size: 90 lines plus test. Risk: low.

## 4. Skip clipping when nothing can be hit (now, identical G-code)
Source of the idea: FullSpectrum `50c0d4f66` (AGPL-3.0). **Do not port the commit**: it also keeps whole paths without clipping (order and direction of pieces may differ), adds a cache and environment switches.

Take only the safe half: an include mask that is nowhere near the path gives an empty result. In `append_clipped_path()` (`GCode.cpp` 4530), before the first `intersection_pl`:
```cpp
if (include_masks != nullptr && !include_masks->empty() && !may_touch(src_path.polyline, *include_masks))
    return;
```
`may_touch` compares the smallest/largest x and y of the path with those of every contour, grown by `SCALED_EPSILON`.

Traps:
- An **empty** include mask means "do not clip", not "nothing". Keep the `empty()` test first.
- `BoundingBox::defined` is false for a line parallel to an axis (`BoundingBox.hpp` 23). Compare min/max by hand; do not use `overlap()` or `defined`.
- Not for the exclude mask: returning the path without `diff_pl` may change its points or direction. Leave it.
- Compute the boxes of the mask once per call of `clip_extrusion_collection_for_local_z()` and pass them down, not per path.

Why: during export only about 1.1 threads are busy for about 9 s, mostly Clipper reading the same masks again for every path [measured by sampling]. How many calls end empty is unknown: count them once in the log. Under 20 % empty: drop the item.

With `ORCA_LOCAL_Z_VALIDATE` set, run the clipping anyway and log an error if it is not empty. Size: 40 lines. Risk: low.

## 5. `append` without a new allocation (now, identical G-code)
Source: OrcaSlicer PR 15985, merged 2026-10-21 as `91ad695` (AGPL-3.0). `libslic3r.h`, the overload with `&&src`:
```cpp
    else
        dest.insert(dest.end(), std::make_move_iterator(src.begin()), std::make_move_iterator(src.end()));
```
instead of `reserve(exact size)` plus `back_inserter`, which allocated on every call. `src` is still cleared after it. Size: 3 lines. Risk: very low.

**Nothing else from this PR**: later reviews found changed painted areas, top surfaces taken for infill (fixed there) and a crash (16774).

## 6. Gradient pictures meet the pure filament (now, pictures only)
Source: FullSpectrum `64bed1d07` (AGPL-3.0), `filament_mixer.cpp`.

The mixing model misses the real colours at its ends, so the picture jumps where the pure stretch begins. Computed with our coefficients [measured], share 3 %:

| pair (example colours) | pure | now | corrected |
|---|---|---|---|
| cyan to magenta | 0,160,220 | 13,143,216 | 8,152,216 |
| magenta to yellow | 220,0,120 | 231,0,115 | 221,7,115 |
| magenta to yellow at 97 % | 255,230,0 | 255,205,15 | 253,223,3 |
| black to white at 97 % | 255,255,255 | 234,247,245 | 247,247,250 |

Upstream changes `filament_mixer_lerp` for everything. That also moves the middle of every mix (documented example 47,141,56 becomes 73,143,52), the colour chips and probably the colour matching [assumed]. So: add a new function `filament_mixer_lerp_anchored` with their formula and use it only where a gradient is drawn: `GradientPreview.cpp` 59 and `MixedFilamentDialog.cpp` 2197. Do not change `blend_pair_filament_mixer()` itself: the colour matching and the fixed mixes use it too (`MixedColorMatchHelpers.cpp` 416, 544, 963). **If the package for colour calculation (TD) replaces the mixing model, skip this item.**

Test: their endpoint test, for the new function. `test_mixed_filament_color_golden.cpp` stays as it is. Size: 45 lines plus test. Risk: low.

## 7. Copies with a fixed mix keep their thin passes (now, repair)
Same commit. `PrintObject::copy_layers_from_shared_object()` (`Print.cpp` 2377) copies the plan only `if (has_gradient_filaments() || ...)`. A copy with a fixed mix gets the layers but not the thin passes and prints stripes.

Change: `set_local_z_plan(...)` always; the two gradient members stay in the `if`. The plan is empty for objects without mixing, so nothing changes for them.

Test: two copies of a cube with a fixed 50/50 mix: both show the same passes. All regress projects identical. Size: 4 lines. Risk: low. The first slice of such a plate differs: that is the repair.

## 8. Infill with its own filament stays out of the wall passes (now, repair)
Source: Snapmaker/OrcaSlicer PR 1369 (AGPL-3.0), diff in `up/`. With a fixed mix, "Apply subdivision to infill" and another infill filament, the infill is cut into wall passes and printed in the wrong filament.

- `ToolOrdering.cpp` 107: move `infill_filament_id_1based(region, role)` out of the anonymous namespace, without the unused `layer_tools`; add `local_z_infill_follows_wall(region, role)`; declare both in `ToolOrdering.hpp`.
- `GCode.cpp`, `local_z_entity_enabled`: add the test to the INFILL part, next to `filament_override == 0`.
- `Print.cpp` 146, `layer_has_local_z_extrusions`: the same test, otherwise tower and export disagree.
- Their unit test `test_filament_role_default.cpp`.

Keep our other conditions (`is_body`, `filament_override`, gradients). Gradients are not concerned: their infill is not cut. Test: fixed mix with infill filament 4. Size: 35 lines plus test. Risk: low.

## 9. Nearest wall group first (switch, off, only if time is left)
Source: Snapmaker/OrcaSlicer PR 1156 (AGPL-3.0, **still open there**; merged in EdgeSlicer 896). `GCode::extrude_perimeters` (8307), `Region::append`, `extrusion_entity_has_endpoints` made public.

Measured for us with a stronger version (every wall piece, inner before outer kept): base 12.4 to 12.0 m, mybenchies 37.3 to 31.5 m, x-lying 33.2 to 28.9 m of travel in the sampled layers (every 2nd, 4th, 2nd). For all of mybenchies about 23 m, under a minute, and 2 % fewer trips over 1 mm. The PR only moves whole groups (islands), so it does less here. Its author reports −69 % travel on a print with 142 mixes. Useful for painted models with many patches, not for the owner's current plates.

Key `wall_nearest_group_first`, bool, false; page Quality, next to `wall_sequence`; redo `psGCodeExport` only. Off: old loop unchanged. Size: 60 lines. Risk: low.

The packages "walls" (`walls.md` 76 to 101) and "zshift" (`zshift.md` 145 to 180) change the same loop in `extrude_perimeters`. Do this item after them, or leave it out.

---

## Later or never, and why
- **10 Shorter round of the lower passes.** Best possible order: base 51.7 to 40.8 m, mybenchies 93.9 to 70.9 m for the print [measured]: 20 to 45 s at 500 mm/s. Not counted: today's order ends next to the tower on purpose (`order_instances`, 6815), so part of that is lost again.
- **11 Real moves for Polygon/Polyline.** `Polygon(Polygon&&)` copies today. With real moves any use after a move, unnoticed so far, sees an empty polygon. Needs a search through the whole code.
- **12 OrcaSlicer 16492.** Changes almost every G-code, no reference would match any more.
- **13 `tool_change_lifts()`** (`GCode.cpp` 871). Unknown commands are skipped. Correct for the U1. Before another printer uses it: a list of allowed commands, `false` for all others (then the old, longer way is used).
- **14 `beside()`.** Did not show up in 134 samples. Only worth it with thousands of pieces per layer.
- **15 Conflict check.** 0.05 to 0.1 s.
- Export: masks per layer in parallel. The planner does the same masks in at most 1.2 s, so the gain is about 1 s; most of the time is the clipping itself. Look at it again after item 4.

## Where the slicing time goes (mybenchies, server, 3 threads, 33 to 37 s) [measured]
| stage | time |
|---|---|
| slices and walls | 7.6 s |
| infill | about 6 s |
| check whether supports are needed | 2.2 s |
| tower plan | 1.2 s, serial |
| conflict check | 0.1 s |
| **G-code export** | **14.6 to 18.2 s** |
| – seam visibility (ray casts) | 4.5 s |
| – layers, 1.1 threads busy, mostly Clipper | about 9 s |
| – last pass over the file | about 1 s |

`perf` is blocked on the server, so this comes from log times and 134 stack samples. Shares are rough.

---

## Fine strings on the outside
Travels of 1 mm or more, per metre of visible outer wall [measured]:

| | base | mybenchies (every 2nd layer, scaled) | plain Benchy |
|---|---|---|---|
| between objects or across a gap, pulled back | 32.3 | 111.7 | 35.8 |
| to and from the tower, pulled back | 22.5 | 30.1 | – |
| crosses the line of an outer wall, **not** pulled back | 0 | 2.2 | 0.8 |

**No missing retraction was found.** The last row stays inside the outline of the part: `needs_retraction()` only skips the pull-back if the whole way lies inside the slice (`travel_inside_internal_regions`) or is shorter than 1 mm [read]. Example: an 18 mm way along the inside of a thin cabin wall. The original does the same.

So the strings come from the many trips **with** pull-back (1.5 mm, 2 mm wipe, 220 C). In base about 5,900 trips of this kind, most after sparse infill (1,514) and outer wall (1,116), when the nozzle goes on to the next cube. The stock slicer has 23.8 instead of 32.3 trips between objects per metre on the earlier base plate [measured; may not be the same settings].

What would help:
1. **Item 1**: 25 % fewer trips to the tower and one round over all objects less per layer. The only real lever in this package.
2. Fewer objects per plate, or print by object.
3. Settings, by test print only: dry filament, 5 to 10 C less, part of the pull-back before the wipe (`retract_before_wipe` is 0 %). No default is changed: these are the maker's values and nothing here shows they are wrong.

Also seen: one way of about 44 mm per layer **across the tower** without pull-back in base (between purge and tower wall). It dirties only the tower. That is TODO item 18464; it is planned in the package "tower" (section 3 of `tower.md`).

---

## Checks for the whole package
1. After items 2 to 5 together: every regress project and mybenchies identical to ref40, `diff` of all lines not starting with `;`. Two runs, because of the threads.
2. After 7 and 8: the same, plus the two new mix projects, compared by eye.
3. After 1 and 9 with the options off: identical again. The settings block at the end of the file has new lines, that is expected.
4. All unit tests.
5. Then options on, tests of item 1.

Left on the server, all new: `slicetest/out/speed-prof`, `speed-prof2`, `speed-rank`. They can be deleted.
