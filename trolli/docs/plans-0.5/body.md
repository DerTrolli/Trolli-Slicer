<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Plan: solid body inside (`color_core`) - repairs, fast checker, faces that keep their colour

Tree: `/var/home/trolli/Desktop/New Folder/orca-fork-build/step5` (branch `color-core`, 37c6f806b7). Nothing there was changed.
Words used below: **[read]** = seen in the source, **[measured]** = seen in sliced G-code or run on real geometry, **[assumed]** = not proven.

## 0. Result in short

| Reported | What it really is |
|---|---|
| `k-benchyp` 46.6 mm2 "bottom" at z 7.85 | False alarm. It is the floor of the open cargo box (177.7..184.9 x 149.5..157.4). `body.py` takes every hole that is closed in the layer for "inside" [measured] |
| `k-benchyp` 2.9 mm2 bottom at 38.25 | False alarm of the same kind (chimney hole); it only shows because fault B puts a crumb of the body at the edge of the hole [measured] |
| `h-1wall/3wall/arachne`, `only_modifier` open where the modifier ends (312 to 396 mm2) | Almost all false alarm. The body has a closed wall there. The checker counts the normal sparse infill of the half that has no body on purpose. With 3 walls a real remainder of 11.5 mm2 stays: fault A [measured] |
| `k-benchyp` 20.6 mm2 at the sides | Real, small: **fault A**, sparse infill in strips of colour that are too narrow for a body |
| not reported | **Fault B, the worst one: crumbs of the body stick out through the coloured walls and are visible outside**, in the Benchy at z 11.25, 11.45, 27.05, 38.45 to 38.85 and others. `body.py` printed it only as "colored layers over it (0, 27.05)" and "closest to the outside 0.2 mm" |

Do now: fault B (2 lines), fault A (1 line), the new checker (finished: `/tmp/claude-1000/s/127075739499/scratchpad/plans/body2.py`), and the new switch `color_face_layers`, off by default, for the magenta under the yellow top.

## 1. Fault B: crumbs of the body outside of the model (repair, default)

**Where:** `src/libslic3r/ColorCore.cpp`, `carve()`, lines 244 to 250. Now:

```cpp
            // No line of color fits between the walls and the body: the body takes that place.
            body = diff_ex(inside, opening_ex(diff_ex(inside, body), 0.5f * line));
            // at least two of its own walls side by side, and no crumbs
            body = opening_ex(body, core_line);
            body.erase(std::remove_if(... piece.area() < sqr(scale_(1.5)) ...
```

**Cause [read + measured]:** `opening_ex` shrinks and grows with `jtMiter`, limit 3 (`ClipperUtils.hpp:19,27`). It is not a true opening: a tiny remnant of the shrunk area grows back with corners of up to 3 x 0.45 mm. A remnant of almost nothing becomes a patch of 2.3 to 2.9 mm2. That is more than the crumb limit of 2.25 mm2, so it survives, is cut out of the coloured region including its outer wall, and is printed as body.

Proof: I sliced the mesh of `k-benchyp.3mf` in a small stand-alone program (the repository's own Clipper, the functions of ClipperUtils copied, 240 layers) and ran the steps of `carve()`:

| Last step | Pieces outside of their place | Body in all |
|---|---|---|
| as now | 3 pieces, 4.66 mm2 too far out; each has about 0.8 mm2 in the outer wall and no part that is deep enough | 39,116.5 mm2 |
| `intersection_ex` with the area before the opening | 0 | 39,107.7 mm2 |
| opening with `jtRound` | 0 | 39,067.8 mm2 |

The heights differ from the G-code (21.65, 37.65, 39.05 there), because the remnants depend on the last digits of the coordinates. The kind and size are the same. So the mechanism is proven, not each single crumb.

**Change:** add a helper to the anonymous namespace (before `deep_enough`) and use it:

```cpp
// opening_ex() grows back with mitred corners: from next to nothing it makes a patch that reaches up to three times `delta` out of
// the area, through the walls. An opening never adds anything.
ExPolygons opening_inside(const ExPolygons &area, float delta) { return intersection_ex(opening_ex(area, delta), area); }
```
```cpp
            body = opening_inside(body, core_line);
```
Keep the crumb filter after it: it then sees the true size and removes the remnants. Pieces that go away stay coloured and become solid through fault A.

Use the helper also at the two `opening_ex(..., 0.25f * line)` in `make_solid()` (lines 277 and 284; they can reach 0.3 mm too far; line 283 already clips the first one) and, as `intersection_ex(opening_ex(x, narrow), x)`, in `Layer.cpp` `make_perimeters()` at `surfaces_append(wide, opening_ex(...))`. These last places are caution, no fault was seen there [assumed].
Leave alone: line 157 (`hanging`: too much only makes the body smaller) and line 245 (the inner opening only takes away from the body).

Not `jtRound`: it works, but takes 40 mm2 of good body and makes many points per corner.

## 2. Fault A: sparse infill in strips of colour (repair, default)

**Where:** `ColorCore::close()`, `ColorCore.cpp` lines 318 to 328. In the coloured region, `deep_enough()` marks what is deep enough, and only the rest (`diff_ex(fill, deep)`) becomes solid.

**Cause [read + measured]:** "deep enough" is not the same as "there is a body". `carve()` drops the body where it is narrower than two of its lines (0.9 mm), smaller than 2.25 mm2, or within the wall distance of a neighbouring region (the end of a modifier). There the coloured region is deep, so `close()` leaves it sparse, with no body behind it. In the Benchy: hull walls (z 10.65 to 11.45), around the cargo box (8.85), cabin (19.25 to 19.65), roof (36.45). In `h-3wall`: the strip x 68..69.3 beside the modifier end.

The reason for the old rule: presumably "deep means the body is there" [assumed]. `carve()` has already taken the body out of these slices, so whatever is left in the coloured region is shell by definition.

**Change:** solid everywhere in the coloured region; the depth is no longer needed in `close()`:

```cpp
                const ExPolygons fill = to_expolygons(region->fill_surfaces.surfaces);
                // Around a body everything is solid. Where it is deep enough but no body fits in (narrow strips, the end of a modifier),
                // sparse infill would be seen through the walls.
                ExPolygons deep;
                if (body) {
                    deep = fill;
                    for (int k = 1; ...)   // as now
                }
                make_solid(*region, body ? diff_ex(fill, deep) : fill, float(region->flow(frSolidInfill).scaled_spacing()));
```
Remove the now unused `const double depth = hiding_depth(object);` and the capture `depth` in `close()`. `hiding_depth()` and `deep_enough()` stay, `carve()` uses them.

Effects:
- `make_solid()` only touches `stInternal`, so real tops, bottoms and bridges keep their type.
- The strip prints with `solid_infill_filament` instead of the sparse one, which is the wanted colour.
- `close()` still runs before `process_external_surfaces()` and `bridge_over_infill()`, so internal bridges are found as before.
- A little more plastic: strips below 0.9 mm, and up to 1.2 mm along the end of a modifier.
- With `color_core` off, `any_core()` returns early in both functions: byte-identical.

## 3. End of a modifier (`only_modifier`): no further change

The body is closed there [measured, pictures of h-1wall and h-3wall]: its own wall runs all the way round, 1 to 3 walls behind the modifier boundary. The other half has no body because the user asked for none there; its infill can be seen from outside, as without the option. A coloured wall between the halves would need regions that are not perimeter compatible (`Layer::is_perimeter_compatible`). That puts a wall seam in the visible outer wall. Do not do it. With change 2 the strip beside the body is solid too.

## 4. The checker: `body2.py` (written and tested)

File: `/tmp/claude-1000/s/127075739499/scratchpad/plans/body2.py`. Copy it to `trolli/tools/slicecheck/body.py` and to the server only if Pillow is there (it is not; run it on the PC as before). Needs Python 3 and Pillow only.

Why the old one was slow: `ImageDraw.floodfill` walks pixel by pixel in Python, up to 40 comparisons with opening per layer and direction, growing by rank filters of up to 31 x 31.
Now: free runs per row joined with union-find; one running count of layers per pixel; box filters; processes per layer.

| File | Old | New |
|---|---|---|
| `k-x-lying` | over 500 s, stopped | 10 s |
| `k-benchyp` | - | 5 s |
| `h-*` | - | 5 s |

Before I changed any rule, the leak numbers were the same as in `r40/*.txt` for h-1wall, h-3wall, h-solid and k-benchyp. `k-x-lying` is closed: 0 mm2 in all three cubes, 3 or more layers over and under.

Changed rules:
1. Holes of the object count as outside: a free patch, somewhere wider than 0.7 mm, that touches neither sparse infill nor body. Removes the false alarms at 7.85 and 38.25 (after change 1).
2. `--within NAME:x0,y0,x1,y1`: only this part of the object has a body.
3. `--layers N` lists every place where the body has fewer than N layers over or under it. This finds fault B.
4. Position of each finding, exit code 0 closed / 1 leaks / 2 no body, `--png DIR` for the worst layers. It stops with a message if printed arcs are in the file.

A body wall removed on purpose in one layer is found: 19.1 mm2, exit code 1.
Limits: the filament of the body must not be used for colours (so not for `k-base`, `k-x-flat`, `k-3lay`, `k-own`, `k-1wall`, where it is filament 1); a gap narrower than 0.5 mm is not reported; `--layers` does not change the exit code.

```
python3 body2.py 2 h-3wall.gcode --within only_modifier:68,100,81,140 --layers 5
python3 body2.py 2 k-benchyp.gcode --layers 5 --list 12
python3 body2.py 4 k-x-lying.gcode --layers 3
```

Now (0.4.0) and wanted after changes 1 and 2:

| | 0.4.0 | wanted |
|---|---|---|
| k-benchyp side / bottom | 20.6 / 2.9 mm2 | below 1 / 0 |
| k-benchyp, body with fewer than 5 layers over / under | 10.0 / 7.1 mm2 | only slivers, no piece above 0.4 mm2 |
| k-benchyp closest to the outside | 0.2 mm | about 0.8 mm |
| h-3wall only_modifier (with `--within`) | 11.5 mm2 | 0 |
| h-1wall, h-arachne, h-solid (with `--within`) | 0 | 0 |
| k-x-lying | 0 | 0 |

The slivers: line 245 lets the body fill places where no line of colour fits, up to 0.45 mm wide. That is on purpose.

## 5. Magenta under the unpainted yellow top

### What happens [measured in `base`, cube 2, and on the photo of 2026-12-24]
- The unpainted top does own its colour below: state 0 takes part in `segmentation_top_and_bottom_layers()` (`MultiMaterialSegmentation.cpp:1197 ff.`), 5 layers with `top_color_penetration_layers = 5`.
- **The orange rims left and right:** each layer further down is 0.80 mm narrower (`offset -= extrusion_spacing + extrusion_width`, lines 1412 and 1435). The magenta side regions therefore reach up like stairs: 1 yellow layer over magenta at the edge, 5 only from 3.2 mm inwards.
- **The hourglass in the middle:** below the 5 layers the inside is divided between the painted sides, magenta triangles left and right. 1.0 mm of yellow (TD 9.5) lets about 9 per cent through.

Calculated with the formulas of `ShowThrough.hpp`, yellow over magenta, 0.2 mm layers (CIEDE2000; the photo shows that 3.1 is visible as a flat pattern):

| Layers | 1 | 3 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|
| left over | 62 % | 23 % | 9 % | 5 % | 3 % | 2 % |
| difference | 37 | 9.3 | 3.1 | 1.8 | 1.1 | 0.7 |

### What the body does
With the body on (`k-base`, cube 2) the hourglass is gone: the body lies under the 5 layers. **The rims stay**, layers 2 to 5 are the same stairs. So the body alone is not the answer, and it costs changes on most layers.

### What can be set today
Top paint penetration layers = 8 and top shell layers = 8 removes the hourglass, not the rims.

### New option `color_face_layers`
`coInt`, default 0 (off), 0 to 20, per object / part / modifier, `PrintRegionConfig`. With N > 0:
1. Top and bottom faces keep their own colour for N layers, and those are solid.
2. The colour reaches straight down behind the side walls instead of like stairs.

Upstream has nothing like 2: PrusaSlicer 2.9.2, OrcaSlicer main (db9968b9ee) and Bambu Studio master (be7114ea93) all make every layer narrower. Bambu Studio has a `top_color_penetration_inset_step`, but only to spread the same total over merged layers. The first step has a stated reason, "to avoid too narrow area which has overlap of wall line": the side colour needs 2 lines. It stays. Why every further step is added is not written anywhere; presumably teeth between the colours instead of one upright joint, and slopes [assumed]. Hence a switch, off by default.

**Code**

a) `PrintConfig.hpp`, `PrintRegionConfig`, after `top_color_penetration_layers`: `((ConfigOptionInt, color_face_layers))`

b) `PrintConfig.cpp`, after `top_color_penetration_layers` (line 6259):
```cpp
    // Trolli Slicer
    def = this->add("color_face_layers", coInt);
    def->label = L("Solid layers in the color of the face (experimental)");
    def->category = L("Strength");
    def->sidetext = L("layers");
    def->tooltip = L("For painted models: top and bottom faces keep their own color for this many solid layers, right up to the walls of the sides. "
                     "Then the colors of the sides and of the inside do not shine through a flat face. About 8 layers of 0.2 mm hide magenta under yellow. "
                     "0 = off: the paint penetration layers and the shell layers count, and each layer is narrower than the one above.");
    def->min = 0;
    def->max = 20;
    def->mode = comAdvanced;
    def->set_default_value(new ConfigOptionInt(0));
```

c) `PrintObject.cpp`, `region_config_from_model_volume()` (line 3304), before `return config;`. This is the one place where region settings are normalised (as the infill density above it), and it is used by both the first set-up and the later check of the regions, so changes are noticed by themselves:
```cpp
    // Trolli Slicer: faces in their own color for this many solid layers. Without a top or bottom shell there is no face to keep.
    if (const int n = config.color_face_layers.value; n > 0) {
        if (config.top_shell_layers.value > 0) {
            config.top_shell_layers.value             = std::max(config.top_shell_layers.value, n);
            config.top_color_penetration_layers.value = std::max(config.top_color_penetration_layers.value, n);
        }
        if (config.bottom_shell_layers.value > 0) {
            config.bottom_shell_layers.value             = std::max(config.bottom_shell_layers.value, n);
            config.bottom_color_penetration_layers.value = std::max(config.bottom_color_penetration_layers.value, n);
        }
    }
```

d) `MultiMaterialSegmentation.cpp`: in `LayerColorStat` add `bool straight { false }; // Trolli Slicer: color_face_layers`; in `layer_color_stat`, beside the penetration lines, `out.straight |= config.color_face_layers.value > 0;`. In both loops (lines 1412 and 1435) replace the statement by
```cpp
                                if (!stat.straight || offset == 0.f)
                                    offset -= (stat.extrusion_spacing + stat.extrusion_width);
```
`layer_slices_trimmed` is still cut with every layer passed, so on slopes the colour stays 0.8 mm behind the outline of each of them.

e) `PrintObject.cpp`, `invalidate_state_by_config_options()` (line 1106): add `|| opt_key == "color_face_layers"` to the group with `top_color_penetration_layers` (`posSlice`).

f) `Preset.cpp:931` (print options list), `Tab.cpp` page Strength, group Top/bottom shells, after `bottom_color_penetration_layers`; `GUI_Factories.cpp:156` list Strength: `{"color_face_layers", "",1}`.

**Together with other things**
- Off: the condition in d) is always true, c) does nothing. Same lines. Only the settings block at the end of the file has one more line, as with every new key.
- Gradients / Local-Z: only the regions change, before the gradients are planned. A strip of 2 lines beside a face exists already in layer 2 of every such cube; now it is in N layers.
- Body: `carve()` runs after the paint and takes its place from all regions, so the body begins at its own depth (5 layers for yellow) even with N = 8. Point 2 then removes the rims. Body + `color_face_layers` = 5 is the complete answer.
- `body_config()` copies the raised shell layers. The body may get more solid layers of its own under a top [assumed]; harmless.
- Arachne and classic: the strip has the width of two lines, as upstream chose it for both.
- Supports, tower: not touched directly. On layers 2 to N below a face both colours are printed; in most painted models that is so already.
- A modifier cannot lower the value to 0 for an area whose part has N > 0, because the raised numbers are inherited. Say so in the changelog or accept it.

**Cost and risk:** N = 8 instead of 5 means three more solid layers per face, top and bottom (3 before): about 8 layers x 85 per cent of the face. For a 27 mm cube roughly 0.9 to 1 cm3 [estimate]. Side walls of the top 1.6 mm have yellow behind two lines of magenta, before it was magenta: the sides, which the owner likes, may look slightly different there. The joint is upright and not toothed. **Needs a printed comparison before it becomes a default.**

The outermost 0.8 mm keep 1 yellow layer over the side colour. That cannot be avoided without making the side yellow.

## 6. Not worth doing

- Rims by a third way, one line instead of two for the side colour: a region of one line width falls away in classic walls; upstream widened it for that reason.
- Automatic number of layers from the TD: the TD of yellow gives 5, and exactly that was visible on the print. First print 5, 6, 8.
- A tapering or minimum size other than 2.25 mm2 for the body: no fault left that needs it.
- Closing the body against a half without the option (section 3).
- Body on top of `color_core_layers` = more than automatic for faces: possible today by hand.
- The single-colour bridge layer under mixed tops (5th layer of the gradient cubes, one full layer in one filament) also shines through. It belongs to the package about the tops, not here.

## 7. Order and tests

1. Commit "body: no crumbs, solid strips" (sections 1 and 2). 2. Commit checker. 3. Commit `color_face_layers`.

- **Option off:** slice `base`, `x-flat`, `x-lying`, `mybenchies`, `h-off`; without the settings block identical to 0.4.0 (`keep-r40`, `out/`).
- **Body:** slice `h-1wall`, `h-3wall`, `h-arachne`, `h-solid`, `k-benchyp`, `k-benchy`, `k-x-lying`; table in section 4. Look at the pictures of z 11.45, 27.05 and 38.65: walls without a break.
- **Faces:** project `base` with `color_face_layers` 8, cube 2, top 9 layers coloured by tool (`python3 tools.py base8.gcode Cube_id_2_ out.png 8 '#FAE727,#00C3FF,#F54399,#fff' -1 -2 -3 -4 -5 -6 -7 -8 -9` in the same folder as this plan). Wanted: layers 2 to 8 all look like layer 2 today, layer 9 shows the triangles. The same with `k-base` (body on).
- **Slice again** after changing `color_face_layers` 0, 8, 0 in one session: third result = first.
- **Print:** cube 2 alone, three times: off, 5, 8.
- **Documents:** correct CHANGELOG "Known", TODO line 28 and HOW-IT-WORKS: the 50 mm2 at 7.85 and the open modifier side were false alarms of the checker; the real fault was crumbs in the outer wall.

## 8. Sources

- https://raw.githubusercontent.com/bambulab/BambuStudio/master/src/libslic3r/MultiMaterialSegmentation.cpp (last change be7114ea939fdd6c902ec3eaeea87ae8f0a58619)
- https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/MultiMaterialSegmentation.cpp (last change db9968b9ee93df5e2a64d9320927e19cb0bba116)
- https://raw.githubusercontent.com/prusa3d/PrusaSlicer/version_2.9.2/src/libslic3r/MultiMaterialSegmentation.cpp

No code was taken over; the comparison shows that there is none to take.
Test program for section 1: `/tmp/claude-1000/s/127075739499/scratchpad/plans/cl/r.cpp`, started with `cl/run2.sh` (compiles in a throw-away container on the server, writes nothing there).
