# To-do list: Trolli Slicer

Last updated 2026-12-27. "The owner" is the person this project belongs to.

## 1. Current state

Installed: see the status line in the README and `CHANGELOG.md`. The gradient brush of 0.2.0 is gone. Section 2 below is history: the plan that counts has five steps.

### 0.4.0 (branch `color-core`), order of work on 2026-12-24

1. Code (until about 23:25)
   - [x] Closed body inside, off by default; 25 points of the review fixed
   - [x] Straight move over the tower after a tool change; OrcaSlicer 16056, 16113
   - [x] A gradient counts as the filaments it is made of when the prime tower is decided (it went missing in slices from the command line)
   - [x] Filaments of many makers in the setup assistant for printers of other makers; Vyper preset repaired; checker for all presets (`trolli/tools/profilecheck/check.py`)
   - [x] Small optimizations of Full Spectrum, OrcaSlicer, Bambu Studio and PrusaSlicer: travels, retractions, tool changes, color mixing, speed. Only what is proven and small; the rest goes to 0.5
2. [x] One check of all changes by a Fable agent: nothing that stops the version, three small notes
3. Build on the server, unit tests
4. Tests before the owner gets it
   - Option off: the cubes and Benchies have the same model lines as 0.3.9; every difference is one we made on purpose
   - The four gradient Benchies of the owner: tower there, time, plastic, number of tool changes, no line under the height limit, no dip into the tower
   - Hard cases for the body (`mk39.py`): ceiling on a stem, one wall, three walls, modifiers, solid infill; closed on all sides (`body.py`)
   - Setup assistant: the Vyper shows the filament library, the U1 list is the same as before
   - A cube for the Vyper: nozzle hot before the first line, everything inside the bed
5. Install only with the slicer closed; backup of the settings; the old version stays as a package

Later
- [x] No color change inside a wall that bridges open air (found by the owner on 2026-12-25; measured in the four Benchies, z 34.25 at the front window): package `bridge` **0.5.0:** done, always on; 21 wall ends in the air in the four Benchies before, 0 now.
- [x] Solid body: close the gaps found by `body.py` in `k-benchyp` (z 7.85 downwards, sides at 8.85 to 10.85) and in `h-*` (`only_modifier`: open where the modifier ends). The gradient cubes on their edge (`k-x-lying`) took the checker too long: make it faster **0.5.0:** done; most gaps were false alarms of the checker, which is corrected.
- [x] Raft + "no sparse layers": the nozzle dips into the prime tower (test project `f-one`: raft 3, tree supports; `slicetest/out/f-one`). Check with 0.3.9 first, then fix **0.5.0:** done; all lines of a tower layer have one height.
- [ ] Setup assistant with the filament library: look at it in the hidden window, for the Vyper and the U1
- [ ] The GNOME 49 runtime is out of support since 2026-10-18: move to a newer one
- [ ] Test print of the body: 1, 2, 3 colored walls and several colored layers over white, and a Benchy
- [ ] Result of the six cubes printed with 0.3.7 (photos in `trolli/docs/prints`, 2026-12-24): sides very good, barely any bulging. Left to do, all at the top faces:
  - [x] Stripes and a "random" look where lines of pure colors lie side by side (steep and dense gradients); jagged ends of the lines at the borders **0.5.0:** switch "Plan top and bottom layers of gradients together"; needs a print.
  - [x] Crisscross of blue and red on the straight dense gradient: the lines of the layer below, turned by 90 degrees, shine through. Plan the top layers together, not each on its own **0.5.0:** same switch; needs a print.
  - [x] Magenta from inside through an unpainted yellow top: more solid layers in the color of the face, or the solid body **0.5.0:** switch "Solid layers in the color of the face"; needs a print.
  - [x] Teardrops where top lines begin: look at the first millimeter after a retraction (extra pressure, short lines), compare with a print without gradients **0.5.0:** "No retraction on gradient faces up to": 21 instead of 432 retractions on the tops; needs a print.
  - [ ] Fine strings on the outside, had to be removed with a torch. 0.3.9 and 0.4.0 have fewer trips and retractions: compare on the next print
- [x] Mixing at top and bottom faces by stacking layers after their TD (transition depth). Start: Kromacut `autoPaintModel.ts` `calculateTransitionThickness` (AGPL-3.0) **0.5.0:** done as part of the planned faces.

- [ ] Windows version (wish of the owner, 2026-12-25, for a second person with an Anycubic Vyper): built on GitHub from branches `windows-*`, a folder without installer. Every new version: build both, compare the slices
- [ ] Thick seams on round parts of an Anycubic Vyper (reported 2026-12-25; staggered inner seams and coasting did not help). Published firmware has no linear advance, so pressure advance does nothing there. Test print with numbered cylinders, then a better Vyper preset

### Optimizations found on 2026-12-24, for the next versions

- [ ] Plan the tower from the same simplified paths that are exported (move the simplify block in `Print::process()` before `psWipeTower`): only if a slice logs `sequence mismatch`, `reserve exhausted` or `falling back`. None of the 0.3.9 test slices does: https://github.com/ratdoux/OrcaSlicer-FullSpectrum/commit/63117732a
- [ ] `LocalZLoopPieces::beside()`: skip pieces whose boxes are far apart, if layers with thousands of pieces ever get slow (axis-parallel lines have "undefined" boxes)
- [ ] `tool_change_lifts()` skips commands it does not know. Right for the U1; stricter for other printers
- [x] Pull back when the tower is crossed between purge and tower wall. Cleaner tower only, and our version would differ from the tested one: https://github.com/OrcaSlicer/OrcaSlicer/pull/18464 **0.5.0:** switch, off.
- [x] Copies of an object with a fixed mix keep their thin passes. Correct (`Print.cpp:2377`), but no effect with the owner's settings and needs its own slice: https://github.com/ratdoux/OrcaSlicer-FullSpectrum/commit/64bed1d07 **0.5.0:** done.
- [x] Three instead of four tool changes per layer, first for upright gradients (rank per plate). Own idea and the largest possible gain, but needs a printed comparison (`MixedGradient.hpp` `cut_at`): no URL **0.5.0:** switch "Fewer tool changes in gradients", off; needs a printed comparison.
- [ ] Shorter order of wall pieces within a pass, with the pairs from A1 as units. Own idea, related: https://github.com/Snapmaker/OrcaSlicer/pull/1156
- [x] Skip clipping when the boxes are apart. Traps: an empty include mask means "do not clip", and boxes of axis-parallel lines are "undefined": https://github.com/ratdoux/OrcaSlicer-FullSpectrum/commit/50c0d4f66 **0.5.0:** done.
- [x] Tower passes in parallel; pays off on large models: https://github.com/Snapmaker/OrcaSlicer/tree/release_2.5.0 (c264cb9a3) **0.5.0:** done.
- [x] Tower with several material groups (PLA + PETG): do not fill over fresh purge lines. Old code confirmed at `WipeTower2.cpp:2861`: https://github.com/Snapmaker/OrcaSlicer/commit/852dc60 **0.5.0:** done.
- [x] Fixed mixes: keep infill with its own filament out of the wall passes: https://github.com/Snapmaker/OrcaSlicer/pull/1369 **0.5.0:** done.
- [x] Preview colours meet the pure filament at both ends: https://github.com/ratdoux/OrcaSlicer-FullSpectrum/commit/64bed1d07 **0.5.0:** done.
- [ ] Thin passes not below the nozzle's minimum height, only after a test print: https://github.com/Snapmaker/OrcaSlicer/commit/67b0ebae5
- [ ] Lower passes: objects in a shorter round. Own idea, about a minute: no URL
- [ ] Shorter order of infill and support paths; changes almost every G-code: https://github.com/OrcaSlicer/OrcaSlicer/pull/16492
- [x] Print by object: stay high after a filament change: https://github.com/OrcaSlicer/OrcaSlicer/pull/18153 **0.5.0:** done.
- [x] `append` without a new allocation on every call, and real moves for Polygon/Polyline. The second needs a search for uses after a move: https://github.com/OrcaSlicer/OrcaSlicer/pull/15985 **0.5.0:** the first half is done.
- [ ] Faster conflict check. Only 0.05 s on the Benchies, so low priority: https://github.com/OrcaSlicer/OrcaSlicer/pull/17335
- [ ] PETG HF first layer 230 instead of 245 C, only after a test print: https://raw.githubusercontent.com/bambulab/BambuStudio/master/resources/profiles/BBL/filament/Bambu%20PETG%20HF%20%40BBL%20X1C.json

Looked at and not taken
- Continue cut walls where the last piece ended (travel no. 1): replaced by A1, which leaves the visible wall alone
- Full reorder of cut walls and the block order inside a pass, as proposed for tonight: 70 to 90 lines, few retractions saved, inner-before-outer at risk. The idea lives on in B
- Fixed filament rank for ALL gradients (200 lines): brings back a wall stop and a height step in tilted gradients, which all four Benchies are. Only the upright version stays in B
- Gap fill beside its lines (16743): at most 0.3 % time, risk of double lines
- Skip rings below 0.5 mm: leaves holes, changes prints without gradients, saves about 1 min
- Other makers for the U1 by dropping the filter: presets without the U1's tool change values. Already solved for other printers
- Update the whole filament library: 8,000 lines, untestable here, no use on the U1
- Duplicates merged: gap fill leak (2x, now A7), tower fill 852dc60 (2x, now B), 4 -> 3 changes (2x, B and C)

### 0.5.0 (decided by the owner on 2026-12-24; not in 0.4.0, or the step gets too big to test)

- [x] Pull the filament back after every outer wall (OrcaSlicer 16982), better hidden seams (Bambu Studio 2.9.2), slower thin support branches, paint that survives a cut (Bambu Studio 10613); see [the feature list](FEATURE-LIST-2026-12-24.md) **0.5.0:** all four done; the first three are switches.
- [ ] Brick layers and smoother slopes (Z anti-aliasing) as switches that exclude gradients and color mixing. Both directions: with a gradient or mix in use they can not be turned on; with one of them on, adding a gradient or mix says that the two do not work together and which one to turn off. Also when a project or preset is loaded, and as an error before slicing **0.5.0:** smoother slopes with all these questions are in, experimental and never printed. Open: brick layers

- [x] **0.5.0, except that a gradient starts again in each half of a cut.** **One transfer of everything painted onto a changed mesh** (idea of the owner, 2026-12-24): colors and gradients, supports, seams, fuzzy skin, from the old triangles to the new ones. Build it once in libslic3r, not in the tools:
  1. The cut tool uses it first (the surface stays where it was, only the triangles change; the new cut face stays unpainted). Read Bambu Studio 10613 and what OrcaSlicer's texture bake does before writing anything
  2. Then the CNC Kitchen bump mesh / surface textures, see [SURFACE-TEXTURES.md](SURFACE-TEXTURES.md): many more triangles and a moved surface, so look up the old triangle each new one came from, not the nearest one. OrcaSlicer's own texture tool already carries paint over: port that one
  3. Then "Replace with STL", which copied paint by triangle number even onto a different mesh (0.5.0: goes by the surface)
  - Tests: painted area per color before and after, thin painted lines, gradient lines keep their start and end, file size and time with 750,000 triangles

### 1.0: other printers (wish of the owner, 2026-12-24; researched the same day, sources AGPL-3.0 except where noted)

What is in here now are old OrcaSlicer profiles; "a profile exists" does not mean that it prints. The Vyper could not be sliced, and its start G-code pushed filament without waiting for the heat (fixed for 0.4.0, not printed yet).

- [ ] Check of every profile: slice a test cube, look for extrusion before a temperature wait, unknown keys (they are dropped without a word today), missing `G92 E0`, presets hotter than the printer allows (Vyper: 260 C, manual). OrcaSlicer 2.5.4 has `orca_profile_tool.py` (`check`, `gcode-diff`) and a better validator to port
- [ ] Show only what a printer can do: no gradients and mixing with one nozzle and `M600`, no U1 fans and tower rules elsewhere. Mark printers "tested" only after a real print
- [ ] The checker finds start G-code that pushes filament without waiting for the nozzle to heat up for Chuanying X1, Dremel 3D45, Flashforge (15 presets) and Folgertech. Some firmwares wait by themselves: find an official source for each before changing it
- [ ] Presets of 18 makers give speeds in percent where the program only takes a number (the checker lists them); the value of the parent is used instead, often too fast for the first layer. Vyper done; the others need a number from an official source
- [ ] Refresh the single nozzle printers from OrcaSlicer 2.5.4 (Creality, Elegoo, Qidi, Prusa, Sovol, Flashforge, Anycubic). Best together with the move to Snapmaker Orca 2.5.0
- [ ] Bambu Lab X1, P1, A1: new profiles keep their G-code in `include` templates, which this program does not know and drops silently. Then P2S, H2S, A2L. Two or more nozzles (H2D, H2C, X2D, H3C, P3C): code from OrcaSlicer 2.5.4 needed (nozzle grouping, extruder variants, 3mf data). There is no "X3" in either list. Printing over SD card or USB, no cloud, no network plug-in (not free, legal dispute in 2026)
- [ ] For every printer compare our preset with the one of its official slicer, with newer official profiles, and with community profiles that have many downloads and good ratings (the owner printed better, faster and more reliably on the Vyper with such a one). Slice the same cube and the same Benchy with each and explain every difference in time, plastic, speeds, temperatures and start code
- [ ] Rules for that, because only the Snapmaker U1 can be tested for real here: official values are copied unchanged; every deviation needs a source and a reason; a printer is judged by its own official limits, never by the U1 (an old printer is slow for a reason); no number changes only because it looks odd. Automatic checks: temperatures, speeds, accelerations and moves inside the limits of the printer, no extrusion before the nozzle is hot, no command its firmware does not know. Everything but the U1 is marked "not tested on a real printer" until somebody has printed with it
- [ ] Weekly read-only check of the original profiles: compare versions, import into a branch, validate, slice, compare start and end G-code; the owner approves every change
- [ ] Before anything goes public: snapmaker-profiles has no licence file. Cura is LGPL-3.0, its definitions have another format and only serve for comparison

### Comparison with the original slicers (wish of the owner, 2026-12-24)

Everything in the original slicers had a reason. Before one of our changes stays, know that reason and measure that it is not worse for it.

- [ ] Fixed versions of Snapmaker Orca, OrcaSlicer and Bambu Studio beside ours, never as the installed slicer. Ask the owner before the download
- [ ] The same models and settings that match as well as possible: cubes, a plain Benchy, a model with supports, a tall thin one, one with many islands. Compare time, plastic, retractions, travels over open air, seams, pressure changes
- [ ] For each change of ours: what did the original do, why (history of the code, issues), what gets worse. First the retraction rules: fewer pull-backs in infill save time and wear (filament that is pushed and pulled in the hot zone gets soft and grinds), but may leave strings; more pull-backs at outer walls the other way round. Count how often the same piece of filament is pulled back
- [ ] What is only good for gradients must not change prints without gradients

### Gradient plan

- [ ] Step 1: one smooth gradient, bottom to top (built as 0.3.0; waits for the owner's test of the two cubes, then a first small print)
- [ ] Step 2: circular gradients and a repeat length in mm (0.3.1: built, sliced and measured; look at the mixing window and the plate logo, then a print)
- [ ] Step 3: the gradient turns with the model (checkbox) (0.3.2: built, sliced and measured; waits for a print)
- [ ] Step 4: top and bottom faces, first tilted print (0.3.3: built, sliced and measured; waits for a print)
- [ ] Step 5: every painted line with its own start and end (0.3.4: built, sliced and measured; waits for a print)
- [ ] First print of a gradient. Then judge bottom faces with short repeats (up to 45 points off on the first layer, because a piece of line there is at least 3 mm long)
- [ ] Wording in the paint tool: "turned with the model. It turns with the model."
- [ ] 0.3.6, built and installed on 2026-12-24, still to confirm by the owner's prints and use:
  - mixing window larger, resizable, remembers its size; drag filaments into order
  - second start hands the file to the open window (valid D-Bus name in `InstanceCheck.cpp`), `file://` addresses become paths (`FileUri.hpp`)
  - to test on the hidden screen, with the owner's slicer closed: all four tabs of the mixing window at the smallest and a large size, dragging up and down with 2 to 6 filaments, reopening at the last size, double click on a project with the slicer closed and open (file name with spaces)
  - walls do not stop where the filament stays the same, uncut loops stay loops: slicing is tested (`trolli/tools/slicecheck/`); after the build slice the cubes and the Benchy once more with `compare.py` and `cells.py`, look at the preview, then print one cube with 0.3.5 and one with the new version side by side
  - if marks stay at real colour borders: first check the XY offset of the tool heads, the slicer cannot correct that; then think about shorter or staggered line ends
- [ ] Prime tower: `filament_minimal_purge_on_wipe_tower` (15) is the lower limit, a smaller prime volume alone does nothing below it, and tool change ramming adds 5 mm3. Measured on the four Benchys: 42 g -> 22 g with both at 10 and ramming off, 12 g with both at 5. Waits for the owner's print
- [ ] Slicing from the command line drops the prime tower when a plate only uses one gradient (it counts as one filament: `disable_wipe_tower_after_mapping` in `src/Snapmaker_Orca.cpp`). The program window does it right.

### 0.2.0: still open

- [ ] First print on the real printer (a small part: a 20 mm cube with three colours was estimated at about 2 h, most filament going into the prime tower)
- [ ] Not tried by hand in the program: the directions "left-right" and "front-back", "Replace with STL" with an identical mesh, "Reload from disk", merging filaments, batch colour match
- [ ] Cut print time: fewer tool changes and a smaller prime tower for gradients
- [ ] After the batch colour match, undo can put an object with the default filament back on filament 1

### Done up to 0.1.5

- [x] Dark splash, update checker (inactive: it needs a public release URL), gradient preview, plate-name file names
- [x] Device tab (printer's own web page, retries after a failed load), send plate / send all plates / export G-code / export each plate
- [x] "Sync Filament Information" reads the loaded filaments over Moonraker (read only)
- [x] Renamed to Trolli Slicer with its own icon and version; built and tested headless against a mock printer
- [x] First real upload to the printer (owner, 2026-12-24)
- [ ] First real use against the printer: filament sync dialog, Device page (gray up to 0.3.4, fixed in 0.3.5)
- [ ] Rename the remaining "Snapmaker Orca" message boxes (`SLIC3R_APP_FULL_NAME`)

## 2. Gradient v2 (history: replaced by the gradient plan above)

The older gradient filament (colour-mix panel, unchanged): it runs from the lowest to the highest painted layer of that gradient filament over ALL strokes (gaps filled), and the ratio depends on the layer height above the bed, not on the model's own orientation.

0.2.0 takes the paint route (C) with a gradient brush. A to D are built (see section 1); they stay unticked until a real print confirms them. The descriptions below are the planning notes from before the code was written; what differs: 7 fixed shades per colour pair made by alternating whole layers, no blue-noise specks.

- [ ] **A. Each stroke its own start and end.** A stroke = one connected painted region in 3D. Each gets its own ramp. Idea: treat every stroke as its own temporary copy of the gradient row (the slicer already gives rows their own sublayer heights when several are active in one layer). Option to keep the old shared ramp. Preview must show it.
- [ ] **B. Several colours and repeating ("circular") gradients.** Colour list (2 or more), "go back to the first colour", repeat height in mm (blue-red-blue every 10 mm, magenta-cyan-yellow rainbow). The slicer already mixes N colours per layer for other mixed filaments; the preview already has a multi-point colour ramp.
- [ ] **C. Gradient stays fixed to the model when it is rotated.**
  - **Preferred route (your idea):** a "gradient paint" tool. It works out many fixed in-between mixes by maths (blue 1%, 2%, ... magenta) and paints them onto the model along the axis you choose. Paint belongs to the model's surface, so the gradient survives any rotation with no slicer change. Per-stroke start/end (A) and repeating/multi-colour (B) come for free, because the tool simply paints the colours it computes. The preview shows the painted colours directly.
  - **Limits found in the code:** a project holds at most 64 filaments in total (physical + mixed), so on the 4-head U1 that is at most 60 mixed colours, shared by every gradient in the project. Inside one layer the slicer can only split a layer into sublayers of 0.04 to 0.16 mm (default), so very fine steps are realised by alternating over layers, not inside one layer. Practical step count is probably 16 to 30 per ramp.
  - **Needs a measurement:** when a tilted model is painted this way, one layer touches many mixes at once. A headless command-line slice (no window) will measure sublayers per layer, print time and tool changes for 12, 30 and 60 steps before the tool is built.
  - **Fallback:** change the mix inside a single layer in the slicer (bands or per-region pattern). Large; only if the paint route turns out too slow.
- [ ] **D. Preview of all of the above** in Prepare view, not only while painting.

### Research result 1 (literature agent, 2026-12-23; sources unverified by me beyond what the agent opened)

- This slicer's mixing code comes from the "Full Spectrum" OrcaSlicer fork family (the names show up in the mixed-colour files). Its newer releases (v0.9.10 to v0.9.14, github.com/ratdoux/OrcaSlicer-FullSpectrum) have "spatial gradients" of 2 to 4 filaments with stops, saved in the 3MF, one gradient = one recipe (does not use up the 64-filament cap), AGPL-3.0 so it can be merged. Their notes say nothing about a model-fixed axis, per-stroke ends or repeats. Worth checking their source before writing our own.
- Idea with the best fit: store the gradient as start point + axis + length in the model's own coordinates. At slice time take each point of a layer, undo the model's rotation, and get a position t along the axis. The mix for that point is a function of t, so rotating the model on the bed changes nothing.
- Banding without hundreds of colours: a 0.2 mm layer can natively be split into about 6 ratios (0, 20, 40, 60, 80, 100 %). Choose the level per layer with a simple golden-ratio offset (`q = floor(t*(K-1) + frac(layer*0.618)) / (K-1)`, K = 6), so the error alternates layer by layer instead of forming visible steps. A tilted gradient then needs at most about 6 regions per layer (strips along the lines where the level changes), not 60 separate virtual colours.
- Repeat and "back to the first colour": use `t = frac(distance / period)` or a triangle wave `1 - |2*frac(d/period) - 1|`; several stops pick the neighbouring colour pair.
- Tool changes: about 5 to 12 s per swap on the U1; two swaps per layer on a 50 mm part is roughly 40 to 100 minutes of extra time. Alternating the order each layer roughly halves it.

### Research result 2 (code agent, 2026-12-23; read from the source, parts marked inferred by the agent)

How a gradient is built today:
- One gradient filament = one range (first to last painted layer over all strokes), the A share falls linearly with the layer number (default 80% to 20%). Each layer is cut into two passes, B first then A, and the pass thickness is clamped to 0.04 to 0.16 mm.
- **Consequence: a 0.2 mm layer can only hold about 20% to 80% of a colour.** The ends of a gradient never reach a pure colour, and "1%, 2%, 3%" all print as 20%. At 0.10 mm layers the range is 40 to 60%; at 0.28 mm about 43 to 57%. Below 0.08 mm or above 0.32 mm layer height there is no split at all and the gradient falls back to 50/50. First layer is never split.
- Nothing varies the mix inside one layer today (only different gradient filaments side by side). Sublayers apply to walls only unless the option "dithering_local_z_infill" is on, so a flat top surface needs it for a circular gradient.
- Many different mixes of the same two filaments in one layer should NOT add tool changes (the scheduler groups all passes of the same tool); it adds Z moves, retracts, short segments and slicing time. No cap on the number of rows per layer in the code. Hard limit stays 64 filaments.

Options, cheapest first:
1. **Per stroke, no code:** make one copy of the gradient filament per stroke and paint each stroke with its own copy (each copy has its own range). Works in the current build as far as the code goes; whether the filament dialog lets you create duplicates still has to be tried. Automating "new stroke = new copy" is medium work (strokes are not stored, only one state per triangle).
2. **Repeating A-B-A:** small. Triangle wave on the position, measured in mm instead of layers, one new saved field.
3. **Model-fixed direction (recommended, medium):** in the slicer's layer planner take the model-space position of each point of the layer (it already has the matrix that includes the instance rotation), split each gradient region of the layer into parallel strips by that position, each strip its own mix (about 13 levels between 0.04 and 0.16 mm), strips become extra "zones" that the slicer's multi-gradient mode already knows how to print. Store the direction when painting, per object. Risks: strips overlap about 0.2 mm at the seams unless clipped, possible nozzle hits against taller neighbours, rotating a single part inside a multi-part object needs the part's own space.
4. **3 or more colours:** medium, smaller after 3; needs a new saved field (the existing gradient component fields are already used by other mixes).
5. **Automatic per-stroke ranges:** medium to large (split painted triangles into connected patches).
Alternative without slicer change: automatically paint bands with fixed mixes (what you did by hand); survives rotation but uses up the 60 mix slots and has the same 20% floor.
Still to check: the upstream Full Spectrum source (does its "spatial gradient" already use a model-fixed axis?), and a headless slice measurement of strips per layer.

### Research result 3 (prior-art agent on other repos, 2026-12-23; read through a summariser on partly truncated pages, so "none found" means none found in what it read)

- **No repo has a slice-time gradient fixed to the model.** FullSpectrum, Snapmaker's `release_2.5.0`, Bambu Studio and EdgeSlicer's Z gradient all take the position from the layer index or the bed height. The one model-space gradient is EdgeSlicer's **Airbrush** painting tool (github.com/aceRage/EdgeSlicer, AGPL-3.0): it works the ramp out along an axis in the model's own coordinates (the up direction is stored when you paint) and BAKES it into ordinary per-triangle paint using a small "ladder" of mixed colours (default 4 steps) plus blue-noise specks (default 1.0 mm) to hide the steps. So it survives rotation, which is your paint-based idea, and the specks mean few mixes are enough instead of 60. It only looks up existing mixed filaments; creating the ladder colours is left to us.
- **Per-stroke ranges:** nobody has it. Closest: EdgeSlicer's per-part ramp restart; Snapmaker PR 363 starts the pattern per painted zone (our code already has it in `PrintObjectSlice.cpp` around lines 4195-4260 but it records only the start layer).
- **Repeating/cyclic gradients:** none found. FullSpectrum drops duplicate colours (A to B to A is impossible there). **Multi-stop (2 to 4 colours with solid widths):** FullSpectrum and Snapmaker `release_2.5.0`; EdgeSlicer up to 8 stops (its PR text says it is based on a third-party patch of unknown licence, so avoid).
- **Finer ratios than the 20-80% floor:** EdgeSlicer #1371 ("whole-layer deficit round-robin": each layer prints one colour, the ramp averages out over layers; small function `mixed_z_gradient_layer_picks`). Warning from its issue: with a prime tower tool changes doubled (346 to 712) and print time went from about 2 h to 3 h 46 min.
- All candidates are AGPL-3.0, so code can be copied with notices. Our tree is the old single-file layout; EdgeSlicer still uses our function names (`effective_gradient_heights_for_row`, `build_local_z_plan`), Snapmaker `release_2.5.0` and FullSpectrum renamed things and need an adapter.
- Known bugs worth knowing: FullSpectrum #111 (a 33/67 blend prints thicker on the minority colour); Snapmaker #717 (gradient prints flat 50/50 unless "Subdivide Mix Layer" and "Full domain" are on); Snapmaker PR #1339 (clamp fix, not compile-tested).

**Resulting plan:** the paint-baking route is now the main line for "fixed to the model": our own gradient tool that bakes any colour ramp (2 or more colours, repeating, per stroke or per part) into paint on a short ladder of mixes with spatial dithering, ported from EdgeSlicer's Airbrush where it fits. That one design covers rotation lock, per-stroke ends and repeats without touching the slicer's layer planner.

## 3. Open decisions

- [x] Repository: private for now. It is built on Snapmaker's git history, so it can later be pushed into a public fork.
- [ ] Separate app ID and settings folder before going public (see `FORK-PLAN.md`, 7.3)
- [ ] Remaining Snapmaker cloud contacts (preset sync) to remove or keep

## 4. Known limits right now

- Moonraker upload to the real U1 is not tested on hardware (only a fake server will be).
- The camera is not announced by the printer's Moonraker; not confirmed whether it can be reached while it is active.
- The gradient preview range (older gradient filament) is accurate to about one layer and refreshes when a stroke ends.
- Gradient brush: flat tops and bottoms show a hard colour edge; layers in a gradient need two tools (longer prints); a painted gradient is changed by repainting, not by editing; short gradients look coarser; each colour pair uses 7 of the 64 filament slots; not tried on the real printer.

## After the gradient is finished (all steps of the gradient plan), not before

Decided by the owner on 2026-12-24, from the GPU slicing research. In this order:

1. **Skip the "curled wall" estimate when no setting uses it** (OrcaSlicer PR 16113, merged there). About 9% faster on a real multi-plate project, G-code should stay the same.
2. **Small speed fixes that already exist:** OrcaSlicer PR 16183, Bambu Studio PR 13817 (many small islands per layer; not reviewed upstream yet, compare G-code before and after), OrcaSlicer PR 16733 (objects with thousands of parts).
3. **Move the fork to Snapmaker Orca 2.5.0** once it is stable. Brings Clipper2 (faster outlines) and makes later ports easier. Big: 42 of the fork's 62 changed code files changed there too, the gradient files most of all.
4. **Faster tree supports** (OrcaSlicer PRs 17250 and 17248, then 17249). Wanted: the owner prints with tree supports almost all the time. Measured upstream on a Clipper2 base, so after 3. Check first which tree style is used: these are for the non-organic styles.

GPU slicing: dropped. No existing code makes slicing faster.

## Colour calculation with see-through values, and flat faces

- [ ] Calculate mixed colours with the see-through values (TD) of the filaments. Values: `FILAMENT-TD.md`. Today the slicer only shows TD in a tooltip.
- [ ] A painted gradient on a flat top or bottom face should run across the face. Today it always runs along the height, and a flat face has none, so it gets one colour (`gradient_lines()` in GradientField.cpp: less than 1 mm is a speck). Needs a direction per painted line in the slicer and in the preview shader.
- [ ] Bambu Lab filaments for the U1 (the owner prints Bambu PLA Matte nearly always): 33 types are already in `resources/profiles/OrcaFilamentLibrary/filament/Bambu`, but its manifest `OrcaFilamentLibrary.json` is empty, so they do not show. Make presets of their own for the U1, PLA Matte first, on the base of Snapmaker's `PLA Matte @U1`.
- [ ] First print with 0.3.7 (six cubes, evening of 2026-12-24): bumps where one colour is alone, colours of the bottoms, infill behind the walls.

## Speed and memory, measured on 2026-12-26 (0.5.0)

Flame graphs, layer map and all checked suggestions: `trolli/docs/performance/`. Nearly all of it is in 0.5.1.

- [x] Test build (branch `speed-proof`): gradient lines cut on all cores, no debug pictures, model shell calculated once, quick exit, layer outlines freed. Four Benchies 16.2 to 12.5 s, same commands in 38 projects. **0.5.1:** done.
- [x] **0.5.1:** done, four Benchies 8.0 s. Small and only faster: gradient plan on all cores, seam check once for equal models, rewrite of the file with fewer copies, faster settings lookup and text output, helper outlines of tree supports
- [x] **0.5.1:** done. Less RAM: preview tables, free them after upload, smaller move entries, letter pictures and preset copies, unused tables
- [x] Two projects (`h-off`, `zshift-shapes-raft`) switch between two G-codes when sliced again **0.5.1:** settings of the first layer that came by were kept for all layers; fixed, also tree supports, concentric infill and adaptive pressure advance
- [ ] `detect_overhangs` stops after 30 seconds: the result of a huge project can depend on the speed of the computer
- [ ] The order of the objects in a saved project depends on memory addresses (`ObjectToObjectDataMap` in `bbs_3mf.cpp`); the contents are the same
- Left out on purpose: measuring wall overhangs ahead, letter pictures beside the window, Clipper2 (changes the G-code; with the move to 2.5), curled edges with a search tree (U1 projects got slower: 8.29 instead of 8.18 s)
- [ ] Command line only: a model slightly below the bed crashes in `PartPlate::check_outside`
- The tree supports of the owner run as "organic" when the style is on default. The OrcaSlicer changes 17248 to 17252 were measured on other styles, so they are no proven gain here.

## After the big test series of 2026-12-27 (0.5.2)

Results: `trolli/docs/performance/BENCHMARK-0.5.2.md`.

- [x] Endless loop with staggered inner seams, random lightning infill, speed with many copies and holes
- [x] Build and release 0.5.2 (Linux and Windows), tried in the hidden window
- [x] Comparison with five other slicers and with the original: 697 test files, 4,993 runs, interactive page (`trolli/docs/performance/COMPARISON-0.5.2.md`, 2026-12-28)
- [ ] Smoother slopes (`zaa_enabled`) make a test project take 8 times as long: 15 of 16 s while the G-code is written, on one core. Make it faster with the same result
- [ ] Next version: own direction and density for top and bottom are written (2026-12-27, asked for by the owner). Still to do once the speed comparison has finished: keep the 0.5.2 build folder, compile, run `trolli/tools/tests/layer_direction.py` (make, slice, check), compare G-code with the defaults against 0.5.2 (must be the same moves), look at simple and advanced view in the hidden window
- [ ] Find out why PrusaSlicer, Cura and OrcaSlicer are sometimes faster or smaller with one model, and be at least as good everywhere with the same G-code (asked for by the owner 2026-12-27): `trolli/docs/performance/OTHER-SLICERS-PLAN.md`. First hint: walls take twice as long as in PrusaSlicer
- [ ] Recognise equal models from separate files (ten Benchies: about 10 to 3 s)
- [ ] Share cutting and walls between equal models with other colors
- [ ] Gradients: cutting the lines at color borders is still the largest part
- [ ] Steps of different models side by side (OrcaSlicer PR 17335), very detailed models (PR 16741), thousands of parts (PR 16733)
- [ ] Brim and collision check compare every copy with every other one
- [ ] Seam placing on one core (18 % on a model with many painted patches)
- [ ] Tell OrcaSlicer about the unset point in the lightning infill (only with the owner's OK)
