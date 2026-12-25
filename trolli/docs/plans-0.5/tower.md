<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Plan: prime tower

Base: `/var/home/trolli/Desktop/New Folder/orca-fork-build/step5`, commit `37c6f806b7` (0.4.0). Line numbers are of that commit.
All upstream code named here is AGPL-3.0, same as our tree. PR states were read on 2026-12-25.

Words: **nominal** = the normal per-layer filament loop (`tool_changes`). **Local-Z** = the changes for the lower/upper gradient passes (`local_z_tool_changes`). **Compacted tower** = `wipe_tower_no_sparse_layers = 1`.

## 0. Short version, in build order

| # | What | When | Size | G-code changes for |
|---|---|---|---|---|
| A | One height rule for the compacted tower (fault f-one) | tonight, no switch | ~45 lines | only `wipe_tower_no_sparse_layers=1` |
| B | Lift back to the layer height before the tool leaves a compacted tower | tonight, no switch | ~8 lines | only `wipe_tower_no_sparse_layers=1` with a tower below the print |
| C | Fill of a tower with several material groups (852dc60) | tonight, no switch | 12 lines | only towers with 2 or more groups |
| D | By object: stay high after a filament change (18153) | tonight, no switch | 6 lines | only by-object prints that change filament between objects |
| E | Pull back when the tower is crossed (18464) | tonight, switch, **off** | ~50 lines | nothing while off |
| F | Plan the tower from simplified paths (63117732a) | **later** | ~40 lines | should be nothing |
| G | Other stringing/blob ideas | nothing extra tonight | - | - |

A and B belong together. Do not ship A without B.

## 1. Fault f-one: the nozzle dips 0.85 mm into the tower

### 1.1 Cause (read in the source, and measured in the G-code)

`src/libslic3r/GCode.cpp`, `WipeTowerIntegration::tool_change()`. There are two height rules for one tower.

Local-Z branch, lambda `emit_local_z_unplanned_toolchange` (~1531): always the height of the printed layer.

```cpp
const double current_z          = gcodegen.writer().get_position().z();
const double tower_z            = local_z_nominal_layer_z >= 0. ? local_z_nominal_layer_z : current_z;
const double toolchange_print_z = tower_z - gcodegen.config().z_offset.value;
...
append_tcr2(gcodegen, local_z_tcr, extruder_id, tower_z);
```

Nominal branch (~1764): with the option on, the compacted height, which only counts tower layers that were printed.

```cpp
if (gcodegen.config().wipe_tower_no_sparse_layers.value) {
    wipe_tower_z  = m_last_wipe_tower_print_z;
    ignore_sparse = (m_tool_changes[m_layer_idx].size() == 1 &&
                     m_tool_changes[m_layer_idx].front().initial_tool == m_tool_changes[m_layer_idx].front().new_tool &&
                     m_layer_idx != 0);
    if (m_tool_change_idx == 0 && !ignore_sparse)
        wipe_tower_z = m_last_wipe_tower_print_z + m_tool_changes[m_layer_idx].front().layer_height;
}
```

As soon as one tower layer is skipped, the two heights differ for the rest of the print. Measured in `out/f-one/plate_1.gcode`: the raft layers are skipped, the tower starts at z 0.20 while the layer is at 1.25, and the difference stays 1.05 mm. Local-Z purges hang 0.85 mm above the last tower layer, and the next nominal block is printed through them. gcheck: 1023 prints through higher plastic, worst 0.850 mm; 727 travels through plastic; 162 moves straight down.

Two more faults in the same place:

1. **The first tower layer can be lost.** `is_empty_wipe_tower_gcode()` (~1841) has the same sparse test but without `&& m_layer_idx != 0`. The caller asks this function first, so a first layer without a change never prints its tower layer. The planned brim and first-layer speed are missing and the tower starts with a normal layer on the bed. f-one shows this.
2. **A layer that only has Local-Z changes counts as sparse** (nominal size 1, `initial_tool == new_tool`). Its purges would be printed, its wall and fill would not. Read in the source; no test project shows it yet.

### 1.2 Who has it

- Original Snapmaker Orca 2.4.3 and our 0.3.9 (`398ec91172`): yes, by source. The Local-Z height rule came with Snapmaker commit `ac3dafe08a` ("Feat:mix filament (#375)", 2026-05-26). The compaction is older.
- **Not proven by slicing.** The original and the 0.3.8 build both crash on f-one (exit 139, the raft crash that 0.3.9 fixed).
- Needs all three: Local-Z changes, the option on, at least one skipped tower layer. 14 existing test projects without a raft have no skipped layer. For the six cubes, option on and off give the same G-code apart from comment lines (checked with `cmp`).

### 1.3 Second danger: the tool leaves too low

The U1 change G-code lifts **relative** by 1.5 mm (`G91 / G1 Z1.5 / G90`). On a compacted tower that starts from the tower height, not from the print height.

| Project | Changes | Started below the printed top | By more than the 1.5 mm lift | Worst |
|---|---|---|---|---|
| base | 541 | 0 | 0 | 0 |
| f-one | 802 | 441 | 0 | 1.05 mm |
| f-one with 20 raft layers (new, `pt-raft20`) | 802 | 441 | **441** | **6.15 mm** |

In the last project the nozzle travels to the dock below the top of the print. That can hit the model. It was measured in our 0.4.0 G-code, not on the printer.

### 1.4 Repair A: one height rule

Idea from OrcaSlicer PR 15485 (https://github.com/OrcaSlicer/OrcaSlicer/pull/15485, merged, `82e91bd472`): work out all compacted heights once. Upstream has no Local-Z, so the sparse test must be extended.

`src/libslic3r/GCode.hpp`, class `WipeTowerIntegration`, private:

```cpp
// Trolli Slicer: height of every tower layer when layers without a change are left out. Idea: OrcaSlicer PR 15485, AGPL-3.0
bool   tower_layer_is_sparse(size_t layer) const;
double compacted_tower_z(size_t layer, double base_z) const;
```

`src/libslic3r/GCode.cpp`, before `tool_change()`:

```cpp
bool WipeTowerIntegration::tower_layer_is_sparse(size_t layer) const
{
    if (layer == 0 || layer >= m_tool_changes.size())
        return false; // the first layer carries the brim, see Snapmaker/OrcaSlicer PR 1324
    if (layer < m_local_z_tool_changes.size() && !m_local_z_tool_changes[layer].empty())
        return false; // its purges need the wall and the fill of this layer
    const auto &changes = m_tool_changes[layer];
    return changes.size() == 1 && changes.front().initial_tool == changes.front().new_tool;
}

double WipeTowerIntegration::compacted_tower_z(size_t layer, double base_z) const
{
    double z = base_z;
    for (size_t i = 0; i <= layer && i < m_tool_changes.size(); ++i)
        if (!m_tool_changes[i].empty() && !tower_layer_is_sparse(i))
            z += m_tool_changes[i].front().layer_height;
    return z;
}
```

The loop is quadratic over the print. 2000 layers with 6 changes are about 12 million additions, which is fine. A cached vector is also fine; fill it on first use, not in the constructor, because `m_rib_offset` style setters run after it.

Changes in `tool_change()`:

1. **Non-BBL nominal branch**: `ignore_sparse = tower_layer_is_sparse(m_layer_idx);` and `wipe_tower_z = compacted_tower_z(m_layer_idx, gcodegen.config().z_offset.value);`. Remove the `m_tool_change_idx == 0` step. `m_last_wipe_tower_print_z` then serves only the BBL branch.
2. **Local-Z lambda**: keep `toolchange_print_z` on the nominal height, because it feeds placeholders. Split the height:

```cpp
const double nominal_z          = local_z_nominal_layer_z >= 0. ? local_z_nominal_layer_z : current_z;
const double toolchange_print_z = nominal_z - gcodegen.config().z_offset.value;
const bool   compacted          = gcodegen.config().wipe_tower_no_sparse_layers.value && !gcodegen.is_BBL_Printer() &&
                                  m_layer_idx >= 0 && size_t(m_layer_idx) < m_tool_changes.size();
const double tower_z            = compacted ? compacted_tower_z(size_t(m_layer_idx), gcodegen.config().z_offset.value) : nominal_z;
```

   All three users of `tower_z` in the lambda (preplanned, mini-toolchange, manual reserve) then follow.
3. **`is_empty_wipe_tower_gcode()`**: for non-BBL `ignore_sparse = tower_layer_is_sparse(m_layer_idx)`. BBL keeps its present test. Reference: Snapmaker PR 1324 (https://github.com/Snapmaker/OrcaSlicer/pull/1324, open, head `bc759079d76a`).

Leave alone:

- The BBL branch and `append_tcr`. The option is hidden for BBL printers in `ConfigManipulation.cpp` ~849, and we cannot test it. So BBL + Local-Z + this option stays unrepaired; write that in the known gaps.
- `emit_local_z_toolchange` (~7012), "Local-Z rise before the prime tower". It lifts to the nominal height before the trip; `append_tcr2` then goes down over the tower. That order is safe.
- `WipeTower2.cpp`. Its layer depth already counts Local-Z changes.

Base height: today it starts at 0 and ignores `z_offset`. The new base is `z_offset`, as in PR 15485. Same result for `z_offset = 0`.

### 1.5 Repair B: lift before the change

Snapmaker PR 967 (https://github.com/Snapmaker/OrcaSlicer/pull/967, open, head `75b7b03f6c79`); same idea merged in OrcaSlicer PR 15441 (`29e1899571`). In `append_tcr2`, directly before `std::string toolchange_gcode_str = end_filament_gcode_str;`:

```cpp
// Trolli Slicer: a compacted tower is lower than the print, the change G-code lifts only from where the nozzle is.
if (!tcr.priming && needs_toolchange && current_z - z > EPSILON) {
    std::string restore = gcodegen.writer().travel_to_z(current_z, "Restore layer Z before toolchange", true);
    check_add_eol(restore);
    end_filament_gcode_str += restore;
}
```

- The place is right: the ramming is already in `end_filament_gcode_str` and the long tool change retraction is done. The park move beside the tower and the change come after it.
- `force = true` is needed. Without it `travel_to_z_impl` writes no move when the target lies between the nominal and the lifted height.
- The way down exists already: "Force restore layer Z" with `z`.
- Snapmaker PR 1267 does the same with a placeholder. Not needed here.

**Blob at the end of the visit.** The last block of `append_tcr2` is:

```cpp
if (!is_approx(z, current_z)) {
    gcode += gcodegen.writer().retract();
    gcode += gcodegen.writer().travel_to_z(current_z, "Travel back up to the topmost object layer.");
    gcode += gcodegen.writer().unretract();
}
```

The last `unretract()` pushes filament out in the air above the tower, just before the trip to the model. The `else` branch ends pulled back. Remove that one line, so both branches end the same. The next extrusion calls `unretract()` itself (assumed from the `else` branch working this way; check in the G-code that E is balanced).

### 1.6 What stays the user's job

The head still goes down beside a taller print. A and B do not check whether the head has room. The option is `comDevelop` and its tooltip says so. The upstream clearance check (PR 15485; PR 15442 was closed) is a later item. Add one sentence to the tooltip: "Keep the tower well away from the objects."

Fallback if A fails its tests: treat the option as off when the print has Local-Z changes (define one helper and use it in both functions). That is safe and loses only the saving.

### 1.7 Interactions

- Gradients/Local-Z: the subject of the repair. Pass heights on the model do not change.
- `color_core`, Arachne, classic walls: not touched; only tower heights change.
- Tree supports and raft: this is the case that shows the fault. Support layers only decide which tower layers are skipped.
- Variable layer height: heights come from each planned tower layer (assumed fine, one test wanted).
- Preview: `toolchange_z` gets the real tower height.

### 1.8 Tests

1. Option **off**: all existing projects byte-identical apart from date/version lines.
2. `e-nosparse`: moves identical to today.
3. `f-one`: gcheck reports none of "prints through higher plastic", "travels through plastic", "straight down into plastic". The first tower block is on layer 1 at 0.25. My simulation (tower blocks lowered with a script, not the real slicer) already gives zero for these three.
4. `pt-raft20`: `height.py` reports 0 changes below the top (today 441).
5. New project, tall one-colour part beside a 5 mm gradient cube, no raft, option on: covers skipped layers in the middle and at the end.
6. Unit test: helper results for {change, none, Local-Z only, change}, plus layer 0 without a change. `tests/libslic3r/test_wipe_tower_toolchange.cpp` builds such an object already and its expectations still hold. It is not in our test target; try adding it to `trolli/tools/tests/native/CMakeLists.txt` (not tried whether mini_catch covers it).

## 2. Several material groups (Snapmaker 852dc60e6)

https://github.com/Snapmaker/OrcaSlicer/commit/852dc60e6

**Fault, read in the source.** `WipeTower2::finish_layer_new()` (~2858) fills every group from its start, also where the purge lines of this layer already are:

```cpp
fill_boxes.emplace_back(Vec2f(m_perimeter_width, block.start_depth + m_perimeter_width),
                        m_wipe_tower_width - 2 * m_perimeter_width, block_fill_height);
```

**Change.** Take the hunk as it is; our lines are the same as its "before" side. It starts at `max(block.cur_depth, block.start_depth + m_perimeter_width)`, ends at `start_depth + layer_depth - m_perimeter_width`, and skips groups that are used up.

**Effect.** Only when `m_wipe_tower_blocks.size() > 1`, so filaments with different `filament_adhesiveness_category`. The test project has 100 for all, and I found no U1 profile that sets it. It is rare for this owner, but a clear repair and nothing changes with one group.

**Tests.** (1) All existing projects byte-identical. (2) A copy of `base` with categories 100, 100, 200 and a short script that looks for tower lines printed twice in one layer. gcheck does not see overlap at the same height. (3) The upstream test sits in `tests/fff_print`, which our server script does not build; do not spend the night on that.

## 3. Pull back when the tower is crossed (OrcaSlicer PR 18464)

https://github.com/OrcaSlicer/OrcaSlicer/pull/18464, merged 2026-12-19, `9fcf653ea6`.

**Finding.** `merge_tcr()` (`WipeTower2.cpp` 3323) joins the purge and the layer finish with a bare move and a primed nozzle:

```cpp
std::string travel_gcode = "G1 X" + ... + " Y" + ... + " F7200\n";
```

| Project | Primed crossings over 1 mm | Total | Longest |
|---|---|---|---|
| base | 272 | 5.9 m | 39.2 mm |
| mybenchies | 633 | 9.5 m | 30.1 mm |
| x-flat | 174 | 2.8 m | 42.4 mm |

The strings land on the tower, not on the model. They can build up and be carried along. I have no proof that they cause the strings the owner sees.

**Why the original does it.** The joiner assumes the finish starts where the purge ended. That holds only for the last change of a layer (explained in the PR).

**Design.** The upstream version uses placeholders that `GCode.cpp` fills for one filament. Here one joined result can hold crossings of the old and the new filament, so write the moves directly, as the tower already does in its wall gaps (`writer.retract(retract_length, retract_speed)`, ~2436).

- `merge_tcr(first, second, const std::vector<WipeTower2::FilamentParameters>* filpar = nullptr)`. With `nullptr` the output is exactly as today.
- In `if (need_insert_travel)`: take `par = (*filpar)[first.new_tool]`. If `par.retract_length > 0` and distance >= `par.retract_min_travel`, write: `G1 E-<len> F<speed*60>`, the travel, `G1 E<len> F<speed*60>`, `G1 F7200`. The last line keeps the speed the next block expects.
- New `float retract_min_travel = 0.f` in `FilamentParameters` (`WipeTower2.hpp` 154), filled beside `retract_length` (`WipeTower2.cpp` 1607) from `retraction_minimum_travel`.
- New member `m_retract_on_crossing`, read in the constructor beside `m_no_sparse_layers` (1459). Off when `use_firmware_retraction` is on.
- All call sites in `generate_new` (3706, 3715, 3728, 3733, 3748, 3752) pass `m_retract_on_crossing ? &m_filpar : nullptr`.

No lift, unlike upstream: the tower generator does not know the final height of a compacted tower. No wipe either.

`need_insert_travel == false` (the move before a change) stays as it is; `append_tcr2` makes that trip and is already pulled back. The tower needs relative E (`Print.cpp` 1761), so a balanced pair does not disturb the writer.

**Option `wipe_tower_retract_on_crossing`**, coBool, default false. Places: `PrintConfig.cpp` after 5471; `PrintConfig.hpp` 1317; `Preset.cpp` 962; `Print.cpp` 811 (psWipeTower + psSkirtBrim); `Tab.cpp` after 3001; `ConfigManipulation.cpp` 849.

**Cost.** One pair of 1.5 mm at 30 mm/s is 0.1 s: about 27 s for `base`. More pairs also mean more filament grinding; small at this length.

**Tests.** Off: byte-identical. On: gcheck's "long travel, travel after Prime tower" drops from 135 to about 0 in `base`; the sum of E is unchanged; every pair is balanced. Whether it looks better needs a print.

## 4. Plan the tower from the simplified paths (FullSpectrum 63117732a)

https://github.com/ratdoux/OrcaSlicer-FullSpectrum/commit/63117732a

**Finding.** `Print::process()` plans the tower (2650) before it simplifies the paths (2753). A very short piece could exist while planning and be gone when the G-code is written. The order would then not match: "Local-Z preplanned wipe tower sequence mismatch".

**No effect seen.** No log in `slicetest/out` has "mismatch" or "exhausted".

**The commit cannot be taken as it is.** It moves the whole block ahead of the tower, so also ahead of skirt/brim. `Brim.cpp` (for example 167, 505, 1054) reads `support_layers().front()->support_fills`. Simplified support paths could change brims.

**If done later:** split `simplify_extrusion_path()` (`PrintObject.cpp` 719) into walls + infill (before psWipeTower) and support (stays after skirt/brim), with both cache branches of `process()` split the same way. Accept only if every project is byte-identical.

**Decision: later.** It touches the step order of every print and fixes nothing we can show. As a cheap guard tonight, make the test script fail when a log contains one of the two warnings.

## 5. Print by object: stay high after a change (OrcaSlicer PR 18153)

https://github.com/OrcaSlicer/OrcaSlicer/pull/18153, merged 2026-12-06, `1a94122410`.

**Fault, read in the source.** `GCode.cpp` 3497. The U1 change G-code goes to `max_layer_z + 2` in by-object mode. The next line brings the nozzle down to exactly the top of the finished objects, and then it travels across:

```cpp
file.write(m_writer.travel_to_z(m_max_layer_z));
```

**Change:**

```cpp
// Trolli Slicer: not lower than the filament change left the nozzle (OrcaSlicer PR 18153)
if (prime_extruder) {
    const double hop = get_value_at(m_config, m_config.z_hop, ConfigFlowDomain::Filament, initial_extruder_id);
    file.write(m_writer.travel_to_z(std::max(m_max_layer_z + hop, m_writer.get_position().z()), "", true));
} else
    file.write(m_writer.travel_to_z(m_max_layer_z));
```

- If `z_hop` is not a per-filament-domain value in our tree, use `m_config.z_hop.get_at(initial_extruder_id)`, as `GCodeWriter.cpp` 1120 does. Compile check.
- Upstream adds the hop always. I keep the path without a change as it is, because nothing shows a fault there.
- The writer learns the height through `GCodeProcessor::get_last_z_from_gcode`, which reads any `Z` number as absolute. On the U1 it is absolute here. With a relative lift it reads a small number and the `max()` falls back to top + hop, which is still safe.

By object only runs without a prime tower (`&& !has_wipe_tower`), so gradients inside such a print change filament without a tower. That is existing behaviour.

**Tests.** `e-byobj` cannot be used: "Object conflicts were detected when using print-by-object mode" (code -63). New project: two small cubes at least 100 mm apart (clearance radius is 72.5), different filaments, tower off. Check that no XY move between the objects is lower than top + 0.4. By-layer projects byte-identical.

## 6. Stringing and blobs between tower and model

Looked at a full visit in `base` (change 200):

- Model to tower: 2 mm wipe with pull back, 1.5 mm in total, spiral lift 0.4, travel.
- On the tower: ramming, wipe, pull back 10 mm, park 3 mm beside the tower, change, back, push 10 mm, purge.
- Tower to model: wipe back 2 mm, pull back 1.5 mm, lift 0.4, travel, push 1.5 mm.

Nothing is missing on the trips themselves. Already in our tree: the spiral lift on the way to the tower (OrcaSlicer PR 15038) and the return move when the detour leaves the bed (Snapmaker PR 1333). The scar on the tower that OrcaSlicer PR 17110 describes comes from a lift our G-code does not have at that point.

What can still be improved is in this plan: item 3 (primed crossings) and the blob in 1.5 (compacted tower only).

Not planned: longer retraction, more wipe or new speeds. Those are filament settings and need a test print. The owner calls the stringing "very fine", so a retraction/temperature test is more likely to help than new code.

## 7. Not worth it or too risky now

| Idea | Why not |
|---|---|
| Remove `wipe_tower_no_sparse_layers` | It saves plastic on tall prints with few changes |
| Clearance check around a low tower (15485/15442) | Large, and 15442 was not merged |
| Lift on the crossing | Height unknown in the tower generator |
| Pull back/push while moving off the tower (17110) | Open, 1500 lines |
| Skip the push on arrival (18433, `73b509bae6`) | Only for changes without ramming; the U1 projects ram |
| Same repair for BBL printers | Hidden there, cannot be tested |

## 8. Order for tonight

1. C and D (small, separate commits).
2. A + B in one commit, then the tests in 1.8.
3. E with its option.
4. One build, all projects sliced, byte comparison with 0.4.0 at default settings, gcheck on f-one, pt-raft20 and the new projects.

If time runs out, drop E first. A + B matter most, but only for people who switch the option on.

## 9. Read, measured, assumed

- **Read in the source:** both height rules, the lost first layer, the fill of several groups, the by-object height, the step order, the use of support paths by brims.
- **Measured in G-code:** the dips, the constant 1.05 mm, the change heights, the primed crossings, option on = off for the six cubes.
- **Simulated only:** that one height rule removes the dips.
- **Assumed:** variable layer height, the balanced E after dropping the last push, mini_catch being enough for the existing tower test.
- **Not tested at all:** none of the code in this plan has been compiled.

## 10. Files I made (nothing existing was changed)

- PC: `/tmp/claude-1000/s/127075739499/scratchpad/plans/towertrace.py`, `/tmp/claude-1000/s/127075739499/scratchpad/plans/lower.py`, `/tmp/claude-1000/s/127075739499/scratchpad/plans/tower-src/` (PR diffs).
- Server, `~/lab/build/snapmaker-orca/slicetest/plan-tower/`: `height.py`, `sparse.py`, `cross.py`, `lower.py`, `f-one-lowered.gcode`, `pt-raft20.3mf`, `pt-nosparse.3mf` and their output folders.
- Server, logs only: `slicetest/out/stock-f-one/`, `slicetest/out/r038-f-one/`, `/tmp/tt.txt`.
