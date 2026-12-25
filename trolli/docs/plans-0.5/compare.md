<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Comparison: original Snapmaker Orca 2.4.3 against Trolli Slicer 0.4.0

Base of the fork: upstream `4e2cec3ab8`. Ours: `37c6f806b7`, 0.4.0 build 1 (binary md5 `70dbb31e64fccc40c108ce39ab899daf`).
Marks: **[measured]** in G-code, **[read]** in the source, **[assumed]** not checked. Nothing here was printed and nothing was built.

## 0. Result in short

1. **A print in one colour is practically the original.** Cubes, bridge and supports are the same line for line. On a Benchy only the lines
   of internal bridges and the infill beside them move. Cause: one unit repair that upstream made too. Time, plastic, seams, speeds, fan, first layer: same.
2. **Prints in several colours are slightly better:** up to 24 s less per 1 to 4 h, 4 to 17 % less way through the open air. Cause: straight way over the prime tower.
3. **No change of ours has to be limited to gradients.** No plain print got worse in a measurable way, with one small exception (order of objects, section 3.3).
4. **Found faults worth repairing:**
   - A: after the walls of a mix, the nozzle leaves an outer wall without pull-back, up to 23 mm (20 times in one Benchy).
   - B: slicing twice does not always give the same G-code. The original does this too. Upstream has the repair (PR 15563, 15899).
5. **Where the original is ahead:** our gradients pull the filament back far more often (section 5). The most frequent trips are longer than 10 mm, so the pull-backs are needed. A limit on their number is not worth it now.

## 1. How it was done

- Same project file, same machine, both versions from the command line, `--slice 0`. Process "0.20mm High Quality", 2 walls, 15 % grid, retraction 1.5 mm, seam aligned, tree (auto) supports.
- Work folder on the build server: `~/lab/build/snapmaker-orca/slicetest/cmp/` (`proj/`, `out/{stock,ours}-<name>/`, `rep/` second runs, `stat/`).
  Scripts there and in `/tmp/claude-1000/s/127075739499/scratchpad/cmp/`: `mkcmp.py`, `mk2.py` (make projects), `sl.sh` (slice), `slr.sh` (slice again), `cmpstat.cpp` (measure), `tab.py` (table; only in the scratch folder).
- "Open air" = travel outside of the printed area of the layer. "Per 10 mm" = pull-backs per 10 mm of filament, average. "Max in 10 mm" = most pull-backs in any 10 mm. "Same mm" = how often one and the same millimetre is pulled back at most.
- Times are the slicer's estimate, not the printer's.

| Project | What |
|---|---|
| b1, b1c, b1curl, b1t, b1r | one Benchy: Arachne walls, classic walls, slowdown for curled walls on, tree supports, raft + tree supports |
| x-plain, x4w2 | four Benchies: one colour, two colours with tower |
| c6, c6w3 | six cubes: one colour, three colours |
| c2paint, c2skirt, c2skirtobj, c2draft, c2byobj, c4far | two cubes painted in three colours; two colours with skirt (common, per object, 20 layers high); by object; four cubes far apart |
| isl, islw2 | 72 small pillars, one and two colours |
| brg, tee, teei | 34 mm bridge; overhang with support; support interface in a second filament |
| c6mix, mixz, mixzbrim, mixzpaint, b1mixz | fixed mixes: alternating layers (c6mix), with Local-Z passes (the others) |
| base, f-supp, x-lying, x-flat, mybenchies | gradients, for reference |

## 2. Prints without gradients [measured]

### 2.1 Main table (original -> ours, "=" means same)

| Project | Time | Plastic g | Travel m | Open air m | Pull-backs | Per 10 mm | Max in 10 mm | Same mm |
|---|---|---|---|---|---|---|---|---|
| b1 | 46:28 -> 46:27 | 11.89 = | 30.67 -> 30.64 | 6.44 -> 6.43 | 1609 -> 1613 | 4.31 -> 4.33 | 17 = | 14 = |
| b1c | 44:53 -> 44:51 | 11.98 = | 25.85 -> 25.84 | 5.82 = | 1537 -> 1535 | 4.09 -> 4.08 | 39 = | 35 = |
| b1curl | 47:32 -> 47:31 | 11.89 = | 30.67 -> 30.64 | 6.44 -> 6.43 | 1609 -> 1613 | 4.31 -> 4.33 | 17 = | 14 = |
| b1t | 57:41 = | 13.64 -> 13.63 | 40.81 -> 40.84 | 10.02 = | 2567 -> 2571 | 6.00 -> 6.01 | 28 = | 14 = |
| b1r | 1:02:16 = | 14.55 = | 42.60 -> 42.59 | 11.48 -> 11.47 | 2910 -> 2912 | 6.37 -> 6.38 | 30 = | 15 = |
| x-plain | 3:01:10 -> 3:01:06 | 47.43 -> 47.41 | 154.76 -> 154.60 | 52.75 -> 52.73 | 6436 -> 6452 | 4.31 -> 4.33 | 41 = | 14 = |
| c6 | 1:33:08 = | 48.09 = | 55.25 = | 3.24 = | 1620 = | 1.07 = | 2 = | 1 = |
| brg | 20:24 = | 8.60 = | 17.38 = | 7.84 = | 398 = | 1.48 = | 4 = | 1 = |
| tee | 52:26 = | 12.68 = | 27.94 = | 7.90 = | 3534 = | 8.88 = | 64 = | 11 = |
| isl (noise, see 4.2) | 1:11:40 = | 13.18 = | 54.90 -> 54.61 | 26.95 -> 26.70 | 6160 = | 14.89 = | 49 = | 30 = |
| **Several filaments** | | | | | | | | |
| x4w2 | 3:57:42 -> 3:57:18 | 56.57 -> 56.55 | 221.12 -> 218.65 | 113.18 -> 106.41 | 7037 -> 7053 | 3.95 -> 3.96 | 26 = | 14 = |
| c6w3 | 2:42:40 -> 2:42:17 | 60.17 = | 131.43 -> 128.05 | 53.74 -> 45.17 | 2432 = | 1.28 = | 4 = | 2 = |
| c2paint | 2:07:29 -> 2:07:06 | 34.11 = | 112.17 -> 108.82 | 49.20 -> 40.65 | 2903 = | 2.71 = | 5 = | 2 = |
| c2skirt | 1:06:26 -> 1:06:16 | 22.91 = | 44.53 -> 43.16 | 24.73 -> 20.82 | 880 = | 1.22 = | 3 = | 2 = |
| c2skirtobj | 1:06:25 -> 1:06:14 | 22.89 = | 44.57 -> 43.20 | 25.04 -> 21.05 | 881 = | 1.22 = | 3 = | 2 = |
| c2draft | 1:10:32 -> 1:10:21 | 24.32 = | 44.62 -> 43.25 | 21.20 -> 17.88 | 899 = | 1.18 = | 3 = | 2 = |
| c4far | 59:49 -> 59:39 | 19.40 = | 91.75 -> 90.10 | 73.07 -> 69.97 | 1047 = | 1.72 = | 3 = | 2 = |
| c2byobj | 19:49 = | 7.73 = | 8.69 = | 0.30 = | 398 = | 1.64 = | 2 = | 1 = |
| islw2 (partly noise) | 1:26:23 -> 1:26:17 | 15.70 = | 72.89 -> 71.57 | 43.33 -> 41.17 | 6311 = | 12.80 = | 49 = | 27 = |
| teei | 53:25 = | 12.88 = | 28.86 -> 28.77 | 8.62 -> 8.55 | 3547 -> 3545 | 8.78 -> 8.77 | 64 = | 11 = |

Command lines that differ (comments left out): **none** in c6, brg, tee, c2byobj. b1 4,817 of 165,184. x-plain 18,690 of 657,487. c6w3 1,849, c2paint 1,751, c2skirt 990, c4far 754.
In x4w2 and teei the order of the objects differs, so line counts say nothing there.

### 2.2 Line types of one Benchy (b1)

| Line type | Length mm | Filament mm | Time s | Speed mm/s | Fan % | Longest line mm |
|---|---|---|---|---|---|---|
| Outer wall | 32575 = | 1006.0 = | 1139 = | 60 = | 99.2 = | 40.3 = |
| Inner wall | 30292 = | 1091.7 = | 566 = | 150 = | 99.2 = | 55.5 = |
| Overhang wall | 192 = | 6.0 = | 21 = | 10 = | 100 = | 17.7 = |
| Bridge | 1426 = | 35.1 = | 45 = | 50 = | 100 = | 15.1 = |
| **Internal bridge** | 3407 -> 3379 | 139.5 -> 138.4 | 91 = | 75 = | 100 = | 29.1 = |
| **Internal solid infill** | 22814 -> 22828 | 709.7 -> 710.2 | 352 -> 351 | 200 = | 100 = | 33.1 = |
| **Sparse infill** | 17883 -> 17853 | 593.2 -> 592.2 | 237 = | 188 = | 100 = | 28.8 = |
| Top surface | 4081 = | 127.6 = | 105 = | 150 = | 100 = | 20.7 = |
| Bottom surface | 466 = | 21.5 = | 28 = | 105 = | 0 = | 7.4 = |
| Gap infill | 58 = | 0.7 = | 4 = | 250 = | 83.5 = | 1.3 = |

x-plain shows the same: internal bridge 13628 -> 13518 mm, solid 91257 -> 91311, sparse 71532 -> 71412. All other types are the same.

### 2.3 What is the same in every plain project

- Travel through open air without pull-back: 0 in both.
- Seams: number of outer wall pieces and closed loops same. b1: 766 pieces, 747 closed, 92.6 % of the seams within 1 mm of the seam below. Cubes: 100 %.
- First layer (order, speed 50 mm/s, flow, height 0.25), fan commands, flow of each line type, number of tool changes.
- Both skirts are there in both versions.
- `gcheck` finds the same groups of remarks in both. Long travels inside the model without pull-back come from `reduce_infill_retraction`, a setting of the profile; the count stays within 3 % (b1 753 -> 740, x-plain 3012 -> 2960, b1c 685 -> 690).

### 2.4 Projects that do not slice

| Project | Original | Ours |
|---|---|---|
| f-plain | stops: G-code conflict | same |
| e-support | **crash (exit 139)** | stops with a conflict message |

## 3. Every difference and its cause

| # | Our change | Seen in | Reason of the original | Verdict | Limit to gradients? |
|---|---|---|---|---|---|
| 1 | Internal bridge anchors, `b0f94fabea` | all with internal bridges | none, a unit mistake | equal or slightly better | no |
| 2 | Straight over the tower after a change, `4027604293` | all with a tower | keep the new nozzle away from the tower | better on the U1 | no, already limited by "the change lifts" |
| 3 | Tower position in the object order, `9a10af089f` | x4w2 | same intent, wrong unit | equal, see 3.3 | no |
| 4 | Object label ends before a change, `741c647874` | several filaments and objects | overlooked | better (skipping one object) | no |
| 5 | Skirt with the layer's first filament, `a7c5c3d58f` | nothing in these projects | overlooked | repair, no effect here | no |
| 6 | Mix counts as its filaments for the tower, `7c7f347de2` | fixed mixes from the command line | mixes came after that code | better, costs time | no |
| 7 | Curled wall estimate only when used, `b0f94fabea` | nothing | overlooked | faster slicing only | no |
| 8 | Fixed mixes with Local-Z, 0.3.6 and later | mixz* | - | better, one new fault (A) | concerns mixes only |

### 3.1 Internal bridge anchors

[read] `PrintObject::bridge_over_infill()`: original `expand(limiting_area, 0.3*flow.spacing())`, a value in millimetres where the function wants internal units, so practically 0.
Now `0.3 * flow.scaled_spacing()`. The line came with the port from PrusaSlicer (`ee0e6a7227`, 2023). OrcaSlicer merged the same repair as PR 16056 (`674308f691`, 2026-10-03).
The visible walls and tops do not change. Better hold of the bridges is upstream's claim, not measured here.

### 3.2 Straight way over the tower

[read] The detour came with `b626b4be62` (Snapmaker sync, 2026-09-30; also in Bambu's code). It protects the tower from a nozzle that comes back at tower height.
The U1 change G-code lifts 1.5 mm first, so the nozzle passes above. Our test `tool_change_lifts()` needs at least 1 mm of relative lift; printers without it keep the detour. Reported as Snapmaker/OrcaSlicer issue 1363 (open).

Extra way after the changes [measured, `extraway.py`]: c6w3 4202 -> 825 mm, x4w2 4661 -> 720, c4far 1967 -> 325, c2paint 4168 -> 816.

### 3.3 Order of the objects

[read] The original wants the object nearest to the tower last, but passes millimetres to `Point`, so it orders around the corner of the bed.
[measured] c6w3, c4far and c2paint keep their order. Only x4w2 changes (every second layer 0,2 -> 2,0). There the way to the tower grew 46.32 -> 47.51 m.
The whole travel fell by 2.47 m, while the shorter way over the tower alone saves 3.94 m. So the new order costs about **1.5 m of 219 m (0.7 %)** in this project.
This split is a calculation, not a slice with only one change. The order now does what its authors meant, and the loss is a few seconds. Keep it.

### 3.4 Mixes

| Project | Time | Plastic g | Travel m | Open air m | Pull-backs | Per 10 mm | Max in 10 mm | Same mm |
|---|---|---|---|---|---|---|---|---|
| c6mix | 1:45:50 -> 2:07:38 | 48.09 -> 54.84 | 55.25 -> 83.86 | 3.24 -> 22.88 | 1487 -> 1957 | 0.98 -> 1.13 | 2 -> 3 | 1 -> 2 |
| mixz | 3:27:08 -> 4:10:44 | 47.55 -> 61.02 | 123.68 -> 182.61 | 7.97 -> 45.37 | 2961 -> 3900 | 1.98 -> 2.03 | 3 -> 4 | 1 -> 2 |
| mixzbrim | 1:27:23 -> 2:11:02 | 16.16 -> 29.64 | 39.16 -> 101.04 | 1.46 -> 42.24 | 812 -> 1752 | 1.60 -> 1.88 | 3 -> 4 | 1 -> 2 |
| b1mixz | 1:58:50 -> 3:00:48 | 11.90 -> 26.94 | 45.05 -> 152.48 | 14.39 -> 95.50 | 2113 -> 3968 | 5.66 -> 4.68 | 28 -> 17 | 13 -> 14 |
| mixzpaint (tower in both) | 3:44:43 -> 3:42:47 | 48.50 -> 48.49 | 200.96 -> 184.95 | 106.02 -> 82.29 | 4434 -> 4032 | 2.91 -> 2.64 | 7 -> 6 | 4 -> 2 |

The first four look worse because the original left out the prime tower although it changes the filament 134 to 479 times. That happens on the command line; the original's window already decided correctly [read]. So these rows compare with a print that has no priming at all.
The fair row is **mixzpaint**, with a tower in both: less time, 22 % less way through open air, 9 % fewer pull-backs. `gcheck` there: straight down into plastic 266 -> 0, travel through plastic 98 -> 0.

## 4. Faults found

### 4.1 Fault A: leaves an outer wall without pull-back after mixed walls (repair)

[measured] Travels of more than 1 mm off an outer wall without pull-back: b1mixz original 0, ours **20, longest 23.4 mm**. All other projects: same as the original (1.1 mm at most).

[read] Cause. `GCode::needs_retraction()` forces a pull-back when the last path was an outer wall. It asks `m_last_processor_extrusion_role`. In `GCode::process_layer()` (about line 7374), before the normal part of the layer:

```cpp
// let analyzer tag generator aware of a role type change
if (layer_tools.has_wipe_tower && m_wipe_tower)
    m_last_processor_extrusion_role = erWipeTower;
```

This also runs when the nozzle did not visit the tower. After Local-Z passes, the normal part can start with the same filament, straight from an outer wall. The forced pull-back is then lost.
The code is the original's. It never showed there from the command line because the tower was missing. In the original's window it should happen too [assumed].

The reason for the line: after the tower, the tags `;TYPE`, `;WIDTH`, `;HEIGHT` must be written again. Without a visit to the tower they are still written when they change.

Change, `src/libslic3r/GCode.cpp`:

```cpp
const bool at_the_tower = !gcode_toolchange.empty();   // before gcode += std::move(gcode_toolchange);
...
// Trolli Slicer: walls of a mix or gradient came just before and the nozzle did not go to the tower: keep the role, or the
// pull-back after an outer wall is lost.
if (layer_tools.has_wipe_tower && m_wipe_tower && (at_the_tower || local_z_pass_refs.empty()))
    m_last_processor_extrusion_role = erWipeTower;
```

The part `local_z_pass_refs.empty()` keeps every print without passes byte-identical.
`local_z_pass_refs` (declared at 6706) is in scope there and is not moved from or cleared after 6735 [read].
Conflicts: package "walls" item `retract_after_outer_wall` uses the same variable. Do this repair first; it also makes that option work here.

Test: b1mixz 20 -> 0 long travels off outer walls. c6, b1, c6w3, x4w2 byte-identical. base, mybenchies, x-lying: no such travel today, so expect no or few changes.

### 4.2 Fault B: slicing twice gives different G-code (repair from upstream)

[measured] Same project, same version, two runs, command lines that differ:

| | isl | islw2 | b1, b1c, b1t, tee, c6w3, x4w2 | c2paint | b1mixz | mybenchies | base, x-lying, x-flat, mixzpaint |
|---|---|---|---|---|---|---|---|
| Original | 149,416 | 152,913 | 0 | 0 | 0 | 0 | not run |
| Ours | 153,696 | 148,371 | 0 | 0 | 0 | 1 comment (`;HEIGHT` last digit) | 0 |

In isl the same lines come in another order, on 55 of 60 layers. The travel changes by up to 0.3 m, so differences of that size in the isl rows mean nothing.

[read] Cause. `slice_make_lines()` in `src/libslic3r/TriangleMeshSlicer.cpp` (line 511) collects the lines of a layer from several threads. Their order depends on which thread is faster. The order of the islands and the start points of the loops follow from it.

Repair, both from OrcaSlicer, AGPL-3.0, author notes to keep:

| PR | Commit | What to take |
|---|---|---|
| https://github.com/OrcaSlicer/OrcaSlicer/pull/15563 | `8e064659ad1992d8a83227a6240b006f7165a752` | sort at the end of the first `slice_make_lines()` (line 511), `#include <tuple>` |
| https://github.com/OrcaSlicer/OrcaSlicer/pull/15899 | `390b7d8e6d550a860ef525e372bee5cfc99701b4` | the same sort at the end of `slice_slabs_make_lines()` (line 911) for `at_slice` and `between_slices` of both results; complete order in `post_process_painted_lines()` (`MultiMaterialSegmentation.cpp` 702) |

Do **not** take the rest of 15899: its rewrite of `segmentation_top_and_bottom_layers()` is already in our tree [read].

```cpp
tbb::parallel_for(tbb::blocked_range<size_t>(0, lines.size()), [&lines](const tbb::blocked_range<size_t> &range) {
    for (size_t i = range.begin(); i < range.end(); ++ i)
        std::sort(lines[i].begin(), lines[i].end(), [](const IntersectionLine &l, const IntersectionLine &r) {
            return std::make_tuple(l.edge_a_id, l.edge_b_id, l.a_id, l.b_id, l.a.x(), l.a.y(), l.b.x(), l.b.y(), l.edge_type, l.flags) <
                   std::make_tuple(r.edge_a_id, r.edge_b_id, r.a_id, r.b_id, r.a.x(), r.a.y(), r.b.x(), r.b.y(), r.edge_type, r.flags);
        });
});
```

In `post_process_painted_lines()` the comparison gets three more keys at the end: `color`, `projected_line.a`, `projected_line.b`. Today two colours painted on the same stretch can tie, and chance decides which one wins. That matters for the gradient brush.

**Important for the order of work:** this may change the G-code of any print once (other start points, other order of islands), and upstream only reports that repeated runs agree afterwards, not that old and new G-code agree.
So do it as the **last commit of its own**, after all "option off = identical" checks of the other packages, and then slice the reference files again. Do not mix it with anything else.

No switch: it is a repair of a fault, and a switch would keep the fault alive.

Test: isl, islw2, mybenchies, c2paint five times each, all runs of one project identical apart from the date lines. For b1, x-plain and c6 compare before and after with `compare.py`: same plastic per line type, seam share not lower.

## 5. Gradients, for reference [measured]

The original has no comparable gradient, so this does not judge the look. It shows what ours costs.

| Project | Time | Changes | Travel m | Open air m | Pull-backs | Per 10 mm | Max in 10 mm | Places over 15 in 10 mm | Same mm |
|---|---|---|---|---|---|---|---|---|---|
| base | 5:46:12 -> 5:17:47 | 539 -> 540 | 280.87 -> 391.46 | 90.07 -> 89.35 | 6489 -> 8524 | 2.73 -> 3.66 | 7 -> 52 | 0 -> 402 | 4 -> 15 |
| x-lying | 3:38:33 -> 5:09:00 | 404 -> 541 | 211.26 -> 501.18 | 116.46 -> 176.56 | 3121 -> 8730 | 1.45 -> 3.46 | 9 -> 50 | 0 -> 984 | 5 -> 13 |
| x-flat | 1:09:46 -> 1:07:28 | 84 -> 72 | 50.02 -> 75.47 | 25.12 -> 21.19 | 788 -> 1981 | 1.10 -> 2.79 | 7 -> 65 | 0 -> 872 | 4 -> 16 |
| mybenchies (no tower in the original) | 3:23:49 -> 9:39:48 | 239 -> 925 | 154.76 -> 777.89 | 52.75 -> 369.66 | 6199 -> 25424 | 4.15 -> 10.44 | 40 -> 59 | 65 -> 9683 | 14 -> 25 |

f-supp gives the same numbers as base.

**Is that dangerous for the filament?** Probably not. Plain prints of the original reach similar peaks: 64 in 10 mm under supports, the same millimetre 35 times in a Benchy with classic walls. Cura has a limit for this, and its preset is 90 pull-backs within one retraction length; its base profile for Creality allows 100 in 10 mm. We are at 25 and 65.

**Where do they come from?**

- Walls: base has 2071 pull-backs from inner wall to inner wall, 1968 of them before trips of 10 mm or more. They are needed.
- Tops and bottoms: x-flat 698 from top line to top line, 346 of them before trips under 5 mm. mybenchies 1782, 1404 under 5 mm. Here a better order of the short pieces could help. That is `shorter_travel_order` in the plan "walls", item 6.

`gcheck` also reports "far too little plastic" in base and mybenchies. The places looked at are the thin hidden ends of cut walls, made on purpose. Good against the original: base 182 moves straight into plastic -> 0, 56 travels through plastic -> 0.

## 6. Changes in code that follow

| # | Item | When | Size |
|---|---|---|---|
| 1 | Fault A: keep the role when the tower was not visited | now, no switch | 3 lines |
| 2 | Fault B: fixed order of the sliced lines (15563 + parts of 15899) | now, no switch, **last commit of its own** | ~45 lines |
| 3 | Comparison tools into the source tree | now, no effect on G-code | files only |
| 4 | Limit on pull-backs per filament length | later, only if filament is ever ground down | ~40 lines |
| 5 | Limit any of our changes to gradients, or take one back | never | - |

**Item 3.** Copy `cmpstat.cpp`, `tab.py`, `mkcmp.py`, `mk2.py`, `sl.sh`, `slr.sh` to `trolli/tools/slicecheck/original/`, with a short README. Next version: slice b1, x-plain, c6, c6w3, x4w2, b1mixz, tee, isl and compare with the tables here.

**Item 4, recipe if it is ever wanted.** Source: CuraEngine `src/gcode/GCodeExport.cpp`, `writeRetraction()`, block "handle retraction limitation", AGPL-3.0, read at `bd3670f000`.
It keeps the filament position of the last N pull-backs per tool and leaves out one that would be too many. Ours would sit in `GCode::retract()` before the wipe, never for `toolchange`, and never for travel through open air, which already needs a second test.
Keys: `retraction_count_max` (int, 0 = off) and `retraction_extrusion_window` (mm). Reason against it now: each one left out can leave a string, and at Cura's own presets it would never act on our prints.

## 7. Interactions

| | Item 1 | Item 2 |
|---|---|---|
| Gradients / Local-Z | the only place it acts | order of islands and start points may change once |
| Closed body (`color_core`) | none expected | same slices, other order; run `body2.py` again |
| Arachne, classic | same for both | same for both |
| Tree supports | none | supports use the slices; compare b1t and tee |
| Prime tower | needs a tower; the tower itself does not change | only through the order of the objects' lines |

## 8. Not checked

- No print. No slice with only one of our changes switched off; causes come from the source and from the lines that differ.
- Only the U1 profile at 0.2 mm, one retraction setting, no variable layer height, no ironing, no scarf seam in this comparison.
- Fault A in the original's window.
- Items 1 and 2 were not compiled.
