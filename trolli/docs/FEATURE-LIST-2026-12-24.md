<!-- Result of a research run over other slicers and forks. Pages were read through a summariser: check the source before porting. -->
# Ranked feature plan (24 Dec 2026)

**Read first**
- **step5 is being edited now.** A "color core" feature (the inside in its own filament: `color_core`, `color_core_filament`, `color_core_layers`) is appearing in the code. It touches GCode.cpp, PrintObject.cpp, PrintConfig, Preset and Tab, as do most picks below. Finish it first.
- Line numbers in the checks have shifted. Use the function names below.
- No pick makes prints much shorter. The bigger lever is already in TODO.md: less purging on the prime tower. The four Benchys went from 42 g to 22 g, or 12 g at the lowest setting. That needs a test print, not code.
- Everything is AGPL-3.0. Web sources were read through a page summariser. Nothing was built or sliced for this plan.
- "Six cubes" is our gradient test project; `gcheck.cpp` is our G-code collision checker.

## A) Build now, in this order

**1. Straight move back to the prime tower (small)**
- **What:** after many colour changes the head walks around the tower instead of going straight to it.
- **Benefit:** less dripping on the way and slightly less time. In our 23 Dec G-code, 23 of 92 changes had over 40 mm of extra travel. The reporter's 18.5 h print got only about 3 minutes shorter.
- **Source:** https://github.com/Snapmaker/OrcaSlicer/issues/1363. It is open, with no maintainer reply. Nobody opened the attached patch, so we write these few lines ourselves.
- **Port:** in `WipeTowerIntegration::append_tcr2` (GCode.cpp), replace the `detour_around_wipe_tower` block with one travel to `target_obj`. Keep the parking move before the change. Gradient changes use the same function.
- **Test:** slice the six cubes before and after. Measure travel between each `T` command and the next Z move; loops should drop to 0. Run `gcheck.cpp`. Add a case to `test_wipe_tower_toolchange.cpp`.
- **Risk:** low, with one condition. The reporter says this tower layer is not printed yet, but gradients change filament several times per layer. Safety therefore rests on the 1.5 mm lift in the printer's tool-change macro. It is in our G-code, but a profile without it would need the old route.

**2. Retract after every outer wall (small)**
- **What:** pull filament back when leaving a visible wall, even for a very short hop.
- **Benefit:** fewer dents and less dragged plastic beside seams. It will not cure long strings: we already retract on hops over 1 mm.
- **Source:** https://github.com/OrcaSlicer/OrcaSlicer/pull/16982 (merged; diff read).
- **Port:**
  - Add `retract_after_outer_wall` to PrintConfig, Preset, Tab and the G-code-export list in PrintObject.cpp.
  - Set the flag in `extrude_perimeters`. Clear it after the travel, at a tool change and at the tower.
  - Bypass the minimum-travel exit in `needs_retraction`.
  - Exclude our special `inset_idx` marker, `k_pointillism_path_inset_marker`.
  - Show it as a normal setting (upstream hides it) and start with it off.
- **Test:** count retractions and estimated time on the cubes and a plain model. Upstream reports 1-5% more retractions and about 1% more time.
- **Risk:** low to medium. Gradients have many short hops, so the increase may be larger.

**3. Better hidden seams on multi-colour models (small to medium)**
- **What:** start a wall where a long stretch is hidden inside another colour, so the nozzle settles before reaching the visible part.
- **Benefit:** fewer blobs after colour changes. It helps only where part of a wall is hidden.
- **Source:** Bambu Studio 2.9.2, https://raw.githubusercontent.com/bambulab/BambuStudio/v02.09.02.62/src/libslic3r/GCode/SeamPlacer.cpp (read).
- **Port:** into SeamPlacer.cpp/.hpp:
  - `compute_embedded_headroom`
  - the denser sampling in `process_perimeter_polygon`
  - both `SeamComparator` rules
  - the rule in `align_seam_points` that keeps hidden seams in place
  - the setting `seam_embedded_headroom`; skip the multi-nozzle parts
- **Test:** extend `test_seamplacer.cpp`. Slice a two-colour model and a gradient beside a plain colour, then compare seam positions with `trolli/tools/slicecheck/seams.py`.
- **Risk:** low while off. Bambu's default is 0 (off), so we must find a useful value ourselves. The code is new, with little outside use.

**4. Two tiny fixes (small)**
- **Internal bridges:** a unit mistake makes their anchoring area almost zero.
  - Source: https://github.com/OrcaSlicer/OrcaSlicer/pull/16056 (merged).
  - Port: in `bridge_over_infill` (PrintObject.cpp), change `0.3*flow.spacing()` to `0.3*flow.scaled_spacing()`. I confirmed the bug is still there.
  - Benefit: better support for the layers above sparse infill.
- **Unused calculation:** the slicer estimates curled walls even when no setting uses the result. This is item 1 on our own TODO list.
  - Source: https://github.com/OrcaSlicer/OrcaSlicer/pull/16113 (merged; diff read).
  - Port: in `estimate_curled_extrusions`, also require `slowdown_for_curled_perimeters`, otherwise clear `curled_lines`. Check all values of both settings; our code reads only the first.
  - Benefit: up to about 9% faster slicing in the author's tests, not faster printing.
- **Test:** the second must give identical G-code. The first changes G-code only on models with internal bridges.
- **Risk:** low. Commit them separately.

**5. Slower thin support branches (small)**
- **What:** a separate speed for thin tree branches.
- **Benefit:** fewer curled or knocked-over branches. Works with the default (organic) trees. Supports take slightly longer.
- **Source:** https://github.com/OrcaSlicer/OrcaSlicer/pull/13459 plus its fix https://github.com/OrcaSlicer/OrcaSlicer/pull/18451 (both merged; only the page of the second was read).
- **Port:** `extrude_support` and the small-perimeter logic in GCode.cpp, ExtrusionEntity.hpp, PrintConfig, Preset and Tab. Make both settings per-object, as the fix does, and pass them through `process_flow_value`.
- **Test:** at threshold 0 the G-code must be identical. At 1.2 mm (the testers' value) only thin branches may slow down.
- **Risk:** low.

Items 1-3 and the bridge fix change printed results. Release them one at a time or behind switches, so test prints of 0.3.9 stay comparable.

## B) Next

1. **Flared foot for organic trees**, then the inner scaffold separately ([Bambu source](https://raw.githubusercontent.com/bambulab/BambuStudio/v02.09.02.62/src/libslic3r/Support/TreeSupport3D.cpp), read). Switch off our older foot and add an on/off setting.
2. **Keep paint after cutting** ([PR 10613](https://github.com/bambulab/BambuStudio/pull/10613)). Very useful here, but the 2,427-line main file was not read, and gradient paint must survive too.
3. **Inward wipe on outer walls** ([15407](https://github.com/OrcaSlicer/OrcaSlicer/pull/15407), only with [17160](https://github.com/OrcaSlicer/OrcaSlicer/pull/17160)). Good for clean outsides, but large, only partly read, and it must stay off in gradient passes.
4. **Top surface expansion** ([14296](https://github.com/OrcaSlicer/OrcaSlicer/pull/14296)). Cleaner tops around lettering. Its follow-up #14929 was not read.
5. **Prusa colour mixer as a switchable experiment** ([repository](https://github.com/prusa3d/prusa-fdm-mixer), MIT; code not read). It ignores see-through values (TD), so compare it with the printed cubes first.
6. **Align and distribute buttons** ([Bambu source](https://raw.githubusercontent.com/bambulab/BambuStudio/v02.09.02.62/src/slic3r/GUI/Gizmos/GLGizmoAlignment.cpp), read). Pure comfort, no effect on prints.

## C) Not worth it now

**Already here, fully or mostly**
- Fill connected same colour: untick "Edge detection" in the Fill tool.
- Z-hop to the tower, staying lifted on the way back, tower speed ramp, fewer swaps in mixed layers, Cura comb modes, top-surface line reordering.
- Colour penetration across parts: already happens; upstream only adds a way to stop it.
- Overhang slowdown on long spans: probably covered, not proven by a slice.
- Pattern under top surfaces: set internal solid infill to monotonic.

**Little gain for these prints**
- Tree support speed-ups: the default organic trees gain nothing. **This also applies to item 4 of our TODO speed list.**
- Support ironing for other tree styles: organic trees already have it.
- Merging sparse tower layers: the 0.32 mm limit rules out 0.2 mm layers, and gradients change colour on nearly every layer.
- Prime into objects: saves nothing on gradient layers.
- "No sparse layers" fix: only matters if that setting is on.
- Material-isolated tower: prints are mostly PLA.
- Bridge line width, first-layer infill width, spiral ironing, slowdown by height, avoiding supports on travel, retract after wipe, custom G-code parameters: low value.

**Clashes with gradients or too risky**
- Z anti-aliasing and brick layers: change the same heights as our gradients.
- Wave overhangs, Z-pinning: experimental.
- Waiting for heat at the tower, bucket priming: conflict with this printer's macro, or had failed prints.
- Seam notch, coasting, ooze shield, infill inward moves, dense infill under tops, circle compensation, Z speed smoothing, steeper lift ramp, avoiding curled overhangs: large effort or doubtful results.
- New Prusa seams, seam modifiers: large; pick A3 is cheaper.
- Actual-speed preview, print stability warnings: useful, but medium-sized jobs for later.

**Wait for the move to Snapmaker 2.5**
- Textured model import, skipping failed parts. Image projection is a separate large project.

**Verification gaps:** every candidate has a check, but several rest on descriptions only, as marked. Three other TODO speed items (Orca 16183 and 16733, Bambu 13817) were not checked.

## D) Start with A1, the straight move to the tower

It is the smallest change, the fault is visible in our own G-code, and every gradient colour change passes through that function. The same function is still in Snapmaker's 2.5 code, so waiting would not fix it. It can also be measured fully without a printer.