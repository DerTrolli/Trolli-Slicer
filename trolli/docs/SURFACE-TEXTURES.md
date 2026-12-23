# Surface textures inside the slicer: research (2026-12-23)

Agent research, not yet checked by hand or built. Two parts were read from web pages through a summarising tool, so re-check upstream details in the source before coding.

# Design: surface texture inside the slicer, with paint kept in place

`SRC` = `/var/home/trolli/Desktop/New Folder/snapmaker-orca-linux-v2/src`. I read the local code directly. Upstream code was read through WebFetch, which summarises with a small model, so re-check upstream details in the source before coding. Nothing was edited, built or run.

## Short answer

**Yes, it is feasible, and most of the engine already exists in upstream OrcaSlicer** (https://github.com/OrcaSlicer/OrcaSlicer/pull/14662). Three points shape the design:

1. **Upstream already tracks parent triangles, but does not use that for paint.** Its default bake moves the surface first. It then gives each new triangle one paint state, taken from the nearest old paint (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/slic3r/GUI/Jobs/TextureDisplacementBakeJob.cpp). A large untextured face with half a brush stroke could end up fully painted or fully unpainted.
2. **The fix is to move the paint before the surface moves.** Split the triangles, hand paint from parent to child while everything is still flat, then only move points. The triangle numbering no longer changes, so the paint stays attached.
3. **Leave triangle reduction (decimation) out of the first version.** It is the one step that destroys the parent link.

**Recommendation:** port upstream's engine, replace its paint transfer with the parent-based one, and start with a small panel of our own instead of upstream's very large one.

## 1. How paint survives

### What the code allows
- Paint is stored per face number. Each face can carry its own tree of midpoint splits, so one triangle can be partly painted (`SRC/libslic3r/TriangleSelector.hpp:273`, `serialize` at `SRC/libslic3r/TriangleSelector.cpp:2378`).
- The tree describes splits, not positions. If a face's corners move but its number and corner order stay the same, its paint moves with it.
- Supports, seam, colour and fuzzy skin each have their own independent tree (`SRC/libslic3r/Model.hpp:889-898`).

### Upstream paths that keep the parent link

| Path | Parent known? | Notes |
|---|---|---|
| Classic (`pipeline_v2 = false`) | Yes, `out_source` from `subdivide_mesh_adaptive` | Displacement then keeps the same triangles in the same order. https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureDisplacement.hpp |
| v2, triangle budget 0 | Yes, `face_parent_id` | Its edge flips never cross a parent boundary. https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureBake/TextureBakeFlip.hpp |
| v2 with a budget (the default) | **No**, dropped by decimation | One number per face (`face_color`) does survive. https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureBake/TextureBakePipeline.hpp |

**Use the classic path first**, with step cutting and texture colour off.

### Proposed paint transfer
Run this after subdivision and before displacement, for each new triangle and each paint type:

1. **Face unchanged:** copy its paint tree. Corner order matters, because the tree names a "special side". Upstream's `match_unchanged_faces` and `copy_rotated_paint_tree` handle this (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TriangleSelector.cpp).
2. **Parent has one state:** give the child that state with `set_facet` (`SRC/libslic3r/TriangleSelector.cpp:1571`).
3. **Parent is partly painted:** split the child's paint tree until each piece has one state or reaches a minimum size. Look up states **only inside that parent**, in the flat position.

- **Step 3 has a local template.** The gradient code already splits until uniform or at a minimum edge (`bake_ramp_recursive`, `SRC/libslic3r/TriangleSelector.cpp:696`).
- **Bleeding:** parent-only lookup stops paint jumping through thin walls or around corners, which nearest-point lookup could allow.
- **Accuracy:** steps 1 and 2 are exact. Step 3 is accurate to the minimum piece size. I suggest 0.05 mm, the brush's own cap at normal scale (`PrepareSelectionCursor`, `SRC/libslic3r/TriangleSelector.cpp:748`).
- **No need to cut the mesh along paint borders.** The paint tree can hold the border inside a triangle. The four trees do not nest, so cutting along all of them would create slivers.

**Why not upstream's `remap_painting`?** It suits undeformed surfaces and is a possible fallback. However, upstream's own notes call it too slow for large remeshes (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/slic3r/GUI/Gizmos/GLGizmoTextureDisplacement.cpp).

### Decimation, later and optional
- Before moving the surface, pack the four paint states of each triangle into one label. Carry it in the `face_color` slot. Texture colour uses the same slot, so the two must be combined.
- Upstream's header says faces of different colour never merge. The code summary shows only a strong penalty, not a ban (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureBake/TextureBakeDecimate.cpp). **Do not treat paint borders as protected.**
- Put partly painted triangles, and those touching a paint border, in the hard `locked_faces` list. Heavily painted models may then exceed the triangle budget.

### Same paint, different result
Paint in the right place can still print differently:
- **Supports:** relief on a wall creates small downward-facing surfaces. A support enforcer there may start generating support, because enforcers are projected from downward-facing painted areas (`SRC/libslic3r/PrintObject.cpp:4816`). Upstream's `no_downward_z` option should reduce this.
- **Fuzzy skin** on a textured area will blur the texture. Warn the user.

## 2. Choosing which areas get texture
- Reuse the existing brush, fill and height-range painting for a separate "texture area" mask. Add "whole model" and "clear".
- Offer "use my existing colour or fuzzy-skin area as the mask". This is my addition.
- **First version:** keep the mask only while the tool is open. That avoids upstream's eight extra mask objects per part, and their changes to undo, project files and object IDs. EdgeSlicer had to work around shifted IDs (https://github.com/aceRage/EdgeSlicer/pull/368).
- Skip near-horizontal bottom faces by default to protect bed contact. Upstream has angle limits for this (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureBake/TextureBakeDisplace.hpp).

## 3. Watertightness

| Place | Approach |
|---|---|
| Mask border | Split shared edges once for both neighbours, so no cracks form. Pin the border points (`displace_border = false`) and fade depth to zero (`edge_smoothing`). Refine a narrow band along the border. |
| Sharp edges | Move each shared point once, along one averaged direction. This stays closed, but corners can bulge or stretch. Offer "fade at sharp edges". |
| Touching parts | Each part moves separately, so contact faces can gap or overlap. Leave them untextured. I found nothing in https://github.com/OrcaSlicer/OrcaSlicer/pull/16721 that handles these joints. |
| Bed contact | Bottom snapping does not check the "untextured" flag, so faces near the bed may still change. Classic-path behaviour here needs checking. |
| Thin walls, deep relief | Closed does not mean free of self-intersection. Limit depth and warn. |
| Broken input meshes | Check for open or non-manifold edges first and refuse with a clear message, as Subdivision does (`SRC/libslic3r/TriangleMeshDeal.cpp:65-85`). |

After baking, check open edges, flipped faces and volume. If the result is worse than the input, discard it.

## 4. Undo and re-editing
- **First version:** "Apply" changes the mesh, with one undo step. Follow the Subdivision path (`SRC/slic3r/GUI/GUI_ObjectList.cpp:5972-5983`), but set the transferred paint instead of calling `reset_extra_facets()`. Do not call `clear_before_change_mesh`, which wipes paint on every part (`SRC/slic3r/GUI/Plater.cpp:24008`).
- **Later version:** keep the original mesh, its four paints, the mask and the settings. Every change re-bakes from the original, so errors do not build up. Upstream keeps the settings but not the original mesh.
- **Main difficulty:** paint added *after* baking sits on the textured mesh. It must be carried back, or the user warned that it will be lost.
- **Texturing only while slicing, with the stored mesh unchanged:** not recommended. Colour matching tolerates only about 0.005 mm of distance (`SRC/libslic3r/MultiMaterialSegmentation.cpp:601-603`). Colour, supports, seam and slicing would all need the displaced mesh.

## 5. Memory and speed
Triangles needed to cover 100 cm² of textured surface (my arithmetic, ideal equilateral triangles):

| Edge length | Triangles | Use |
|---|---|---|
| 1.0 mm | about 23,000 | coarse patterns |
| 0.4 mm | about 144,000 | suggested default for a 0.4 mm nozzle |
| 0.2 mm | about 577,000 | fine detail |

- **Refine only the masked area**, plus a border band.
- **Limits:** I suggest aiming for 750,000 triangles, upstream's budget. Warn at 1,000,000, where the slicer already warns (`SRC/slic3r/GUI/GUI_ObjectList.cpp:5804`). In the first version, coarsen the edge length or stop instead of decimating.
- **Memory:** a 750,000-triangle mesh is about 13.5 MB raw, so undo is manageable. Undo is capped at the smaller of 10% of RAM and 1 GiB (`SRC/slic3r/Utils/UndoRedo.cpp:551`). Upstream's 16-million cap costs about 2.9 GB (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureBake/TextureBakeSubdivide.hpp).
- **Likely slow spot:** each paint lookup rebuilds a selector for the whole mesh (`SRC/libslic3r/Model.cpp:3733-3774`). Many colours on a dense mesh will slow slicing. Measure this before optimising.
- Run the bake in the background with progress and Cancel. Drop the result if the model changed meanwhile.

## 6. User interface
A toolbar button, **Surface texture**:

1. **Pick a pattern** from a picture grid, or load your own image.
2. **Choose where:** whole model, or paint the area.
3. **Adjust:** depth (0.4 mm), pattern size (12.5 mm), rotation, raise or carve, fade at edges.
4. **Detail:** Coarse, Normal or Fine, showing the expected triangle count.
5. **Preview**, then **Apply**. Ctrl+Z restores everything.

- After Apply, show: "Texture applied. Colours, supports, seams and fuzzy skin were kept."
- Keep projection type (all-round, cylinder, sphere) under Advanced.
- Tell users that detail smaller than the nozzle width or layer height will not print.

## 7. Staged plan
Effort is relative, not a time estimate.

| Stage | Result | Effort | Main risk |
|---|---|---|---|
| **0. Proof** | Engine and new paint transfer, tests only, no interface | Medium | Upstream uses Eigen 5, this fork 3.3.7. The local paint code has diverged. |
| **1. First useful version** | One texture, whole model or painted area, three projections, one undo step, no decimation | Medium to large | Preview drawing; bulging corners |
| **2. Paint kept elsewhere** | Same transfer for Subdivision; `remap_painting` for Replace with STL and Simplify | Medium | Those tools give no parent link |
| **3. Saved and layered** | Several textures, masks saved in the 3MF | Large | Project format, object IDs, undo |
| **4. Smaller meshes** | Decimation with paint labels and locked borders | Medium | Border drift; budget overrun |
| **5. Re-editable** | Change a texture after applying it | Large | Later paint edits; bigger files |

**Basis for effort:** upstream's change was about 30,000 lines across 159 files. `TextureDisplacement.cpp` is about 320 KB, its panel about 500 KB, and `TextureBake/` has 22 files. The main bake function takes a mesh, layers and mask data, not slicer objects, so a slim port looks realistic. I have not proved that by compiling it.

**Stage 0 must pass these tests:**
- A cube with one big face half-covered by a brush stroke, for all four paint types, with texture only on *other* faces. The stroke must be identical afterwards.
- The same stroke on the textured face. The border may move by no more than the minimum piece size, measured in the flat position.
- A thin wall painted differently on each side, with no bleed-through.
- Mixed-filament gradient paint, preserved.
- Closed mesh before means closed mesh after.
- An untextured model slices to the same G-code as before, apart from the header.

**Existing bug, separate from this feature:** "Replace with STL" copies paint by face number even when the new mesh differs (`SRC/slic3r/GUI/Plater.cpp:14132-14135`). Replacing a painted model with its BumpMesh export can therefore scramble the paint. Until Stage 2, it would be safer to clear the paint and warn when the mesh differs.

**Cheap alternative:** drive fuzzy skin from an image instead of noise (`SRC/libslic3r/Feature/FuzzySkin/FuzzySkin.cpp:96`). Mesh and paint stay untouched and it is much smaller work. It textures walls only, not tops or bottoms, and the random point spacing would have to become regular.

## Decisions for the owner
1. **Real geometry or walls only?** I recommend real geometry.
2. **Slim panel first, or upstream's full tool at once?** I recommend slim. The full tool brings layers and a UV editor sooner, but is far more to merge and test.
3. **Exact paint or smaller meshes by default?** I recommend exact paint.
4. **Which patterns to ship?** Many BumpMesh images, including knurling, Voronoi and tyre treads, have no stated licence. The safe set is the CC0 images, the credited CC BY 4.0 Hero Patterns, and simple patterns we generate ourselves. Otherwise ask CNC Kitchen. Upstream Orca's images also state no licence (https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/README.md).
5. **Is changing a texture after applying it essential?** It costs larger project files and needs a rule for paint added later.
6. **Should textures also bring colour?** I recommend no for now. EdgeSlicer disables that while mixed filaments are active, and this fork's gradients use them.

Credit OrcaSlicer, EdgeSlicer if its port is used, and CNC Kitchen's BumpMesh.

## Not verified (design)

- Nothing was compiled or run. Paint accuracy, mesh quality, speed and slicing time are design expectations, not measurements.
- All upstream OrcaSlicer, EdgeSlicer and BumpMesh code claims come from WebFetch summaries made by a small model, and the largest files were only partly read.
- Whether upstream's classic path can be ported without the rest of the tool. The function signatures suggest it, but dependencies were not traced.
- How upstream's subdivide/prepare step treats the four existing paint types when it replaces the mesh. The relevant part of GLGizmoTextureDisplacement.cpp was not reached.
- The predicted failure of upstream's default transfer on a large, partly painted, untextured face is inferred from one-state-per-triangle logic. No matching issue report was found and it was not tested.
- Upstream's header and code summaries disagree on whether decimation can merge faces of different colour. The design assumes borders are not protected.
- Whether pinning mask borders and the border refinement band give clean results in upstream's classic path, and whether the bottom angle limits, no_downward_z and bottom snapping apply there or only in v2.
- How upstream handles geometric joints between touching parts. The summary of PR #16721 did not mention it.
- That relief makes existing support enforcers generate extra supports is inferred from the local projection code, not tested.
- The 0.05 mm minimum paint piece size, the 0.4 mm default edge length and the triangle counts are my own suggestions and arithmetic.
- Texture image licences, the 159-file/30,000-line size of PR #14662 and the Eigen 5 versus 3.3.7 difference come from the supplied reports or a local code comment, not independently confirmed.

---

# Appendix A: stlTexturizer and prior art

# BumpMesh study and in-slicer texture displacement

Read-only research. Nothing was edited, built, cloned or run. Web pages were read through WebFetch, which summarises with a small model, so constants and "not present" statements are only as reliable as that.

## Headline

**OrcaSlicer already has this feature natively, and its bake carries paint across the new mesh.** The best route is probably to port that C++ tool into this fork, not to translate BumpMesh's JavaScript. The paint transfer has a precision weakness (below) that should be checked or fixed for the "same places" requirement.

## 1. OrcaSlicer "Texture Displacement"

**State**
- [#14662](https://github.com/OrcaSlicer/OrcaSlicer/pull/14662) was merged 2026-10-01 (80 commits, 159 files, about +30,000 lines). The repo is AGPL-3.0.
- [#16148](https://github.com/OrcaSlicer/OrcaSlicer/pull/16148), merged 10-12, saves layers, textures and paint masks in the 3MF.
- [#16394](https://github.com/OrcaSlicer/OrcaSlicer/pull/16394), merged 10-13, keeps existing colours through a bake.
- [#16473](https://github.com/OrcaSlicer/OrcaSlicer/pull/16473), merged 10-15, adds plugin texture packs.
- [#16721](https://github.com/OrcaSlicer/OrcaSlicer/pull/16721), merged 10-22, handles multi-part objects.
- The [releases page](https://github.com/OrcaSlicer/OrcaSlicer/releases) lists it in the stable V2.5.0.

**Features** ([#14662](https://github.com/OrcaSlicer/OrcaSlicer/pull/14662), [TextureDisplacement.hpp](https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureDisplacement.hpp), [wiki](https://www.orcaslicer.com/wiki/print_prepare/prepare_texture_displacement))
- Up to 8 layers, each with its own paint mask; brush, face, connected-area or whole-model selection.
- Projections: triplanar, cylindrical, spherical, LSCM unwrap, from-view, and the model's own UVs.
- Depth (default 0.4 mm), tile size (12.5 mm), rotation, offset, invert, smoothing, blend mode, optional colour.
- Live preview, bake to real geometry, triangle budget, one undo step per bake.
- The current default pipeline (`pipeline_v2`) refines, displaces and simplifies, so topology changes. The #14662 description says topology is kept, which is out of date for the default.
- The pipeline is in [src/libslic3r/TextureBake/](https://api.github.com/repos/OrcaSlicer/OrcaSlicer/contents/src/libslic3r/TextureBake?ref=main): subdivide, regularize, paint test, relocate, edge flip, displace, decimate, bottom clamp/snap, T-junction repair ([pipeline header](https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureBake/TextureBakePipeline.hpp)).

**What happens to existing paint** ([BakeJob, main](https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/slic3r/GUI/Jobs/TextureDisplacementBakeJob.cpp), [BakeJob, v2.5.0](https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/v2.5.0/src/slic3r/GUI/Jobs/TextureDisplacementBakeJob.cpp))
- Supports, seam, multi-material colour and fuzzy-skin paint are all saved, the mesh is swapped, and each is moved with `transfer_facet_paint()`. Baked texture colour is then merged onto the colour paint. The v2.5.0 file has the same four-channel transfer.
- `transfer_facet_paint()` ([source](https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureDisplacement.cpp)) gives each new triangle **one** state: that of the old painted sub-triangle nearest its centroid. It does not split triangles and has no distance cutoff.
- The bake job does not special-case unchanged faces when topology changes.
- It deliberately does not use the generic `restore_painting()` remap, because that needs about 0.01 mm overlap, which a displaced surface does not have.

**Consequences (my inference from the code, not tested)**
- Paint edges are only as fine as the baked triangles. That is fine on densely refined textured areas.
- A large **untextured** triangle carrying a partial brush stroke (for example a support blocker on a flat face) could end up entirely painted or entirely unpainted. This is the main risk against the owner's requirement. Test it first.
- With no cutoff or normal check, thin walls or close surfaces might pick up the other side's paint.

**Suggested improvement (mine, not something Orca does)**
- For unchanged faces, copy the original paint tree exactly, as the `match_unchanged_faces` step added in [#16379](https://github.com/OrcaSlicer/OrcaSlicer/pull/16379) does.
- For displaced faces, split the new triangle where paint states differ, rather than sampling one centroid. BumpMesh's `faceParentId` (child to original triangle) can narrow the lookup, but it is lost on decimation.

Separately, the [wiki](https://www.orcaslicer.com/wiki/print_prepare/prepare_texture_displacement) says geometry-replacing tools (Simplify, Pro-mode subdivide/remesh) drop unbaked paint. The [gizmo's own strings](https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/slic3r/GUI/Gizmos/GLGizmoTextureDisplacement.cpp) say remesh and adaptive subdivision carry it and only uniform subdivision clears it.

## 2. Options for this fork

**Local state** (`/var/home/trolli/Desktop/New Folder/snapmaker-orca-linux-v2`)
- `version.inc` gives base version 2.4.3.
- A grep of `src`, `resources` and `tests` found no `TextureDisplacement`, `remap_painting` or `restore_painting`.
- `src/slic3r/GUI/Plater.cpp`, `clear_before_change_mesh` (about lines 24007-24020), resets all four paint channels on mesh change.
- `fuzzy_skin_facets` already exists (`src/libslic3r/Model.hpp:898`).

**A. Port Orca's tool (recommended)**
- [EdgeSlicer #368](https://github.com/aceRage/EdgeSlicer/pull/368) is a ready port map. [EdgeSlicer](https://api.github.com/repos/aceRage/EdgeSlicer) is AGPL-3.0 and itself a fork of Snapmaker/OrcaSlicer, so it is close to this tree. Follow-ups are in its #535.
- It needed #14662, #16148, the mesh-replacement core of [#13472](https://github.com/OrcaSlicer/OrcaSlicer/pull/13472) (keep paint after mesh change) and several follow-ups.
- Also consider #16394, #16721, #16379, [#16484](https://github.com/OrcaSlicer/OrcaSlicer/pull/16484), and the 2.5.3/2.5.4 fixes ([#17762](https://github.com/OrcaSlicer/OrcaSlicer/pull/17762), [#17984](https://github.com/OrcaSlicer/OrcaSlicer/pull/17984)).
- Its reported pitfalls: merge conflicts (including `bbs_3mf.cpp`), API and toolchain differences, and the new paint-mask object IDs shifting G-code model labels. Its GUI was not tested before merge.

**B. Slice-time displacement (mesh and paint untouched)**
- Offsets toolpaths like fuzzy skin, so it mainly affects walls, not top or bottom surfaces.
- Only draft or unmerged work was found: [Orca #7985](https://github.com/OrcaSlicer/OrcaSlicer/pull/7985) (open draft), [PrusaSlicer #13854](https://github.com/prusa3d/PrusaSlicer/pull/13854) (open, last update 2025-01), [PrusaSlicer #15336](https://github.com/prusa3d/PrusaSlicer/pull/15336) (open, conflicts).

**C. Port BumpMesh to C++**
- Orca's stage order and setting names closely resemble BumpMesh's (including the 750k triangle default). I saw no BumpMesh credit in the Orca files I checked. That is a resemblance, not proof of copying; crediting both in a port is sensible.
- So most of this work already exists in C++.

## 3. BumpMesh (stlTexturizer)

### Code licence
- **AGPL-3.0-only**, copyright 2026 CNCKitchen (Stefan Hermann) ([LICENSE](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/LICENSE), [CONTRIBUTING](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/CONTRIBUTING.md)). No "or later".
- It can be ported into an AGPL-3.0 slicer: keep the copyright and SPDX notices, mark changes, and publish source.
- The in-app popup also allows commercial use of results, disclaims warranty and support, and invites contact to license or embed the tool ([en.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/i18n/en.js)).
- An older [March commit](https://api.github.com/repos/CNCKitchen/stlTexturizer/commits/60e6ee9) barred reselling the tool and required forks to credit and link CNC Kitchen. I did not find those clauses in the current text.

### Pipeline ([exportPipeline.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/exportPipeline.js))
1. **Load** STL, OBJ, 3MF or STEP. Geometry only; 3MF paint attributes are dropped and instances are merged ([stlLoader.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/stlLoader.js)).
2. **Collapse needle edges** ([meshRepair.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/meshRepair.js)).
3. **Subdivide** edges longer than the target, splitting into 2, 3 or 4. Sharp edges (30°) respected, up to 12 passes, returns `faceParentId` ([subdivision.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/subdivision.js)).
4. **Regularize**: collapse slivers (aspect over 5, 15° normal limit, 0.03 mm plane deviation), then subdivide again. Parent IDs survive ([regularize.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/regularize.js)).
5. **Displace** along smooth normals with bilinear sampling, mitred creases, masks and falloff, one move per welded vertex so it stays watertight ([displacement.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/displacement.js)).
6. **Decimate** (export only): quadric simplification with boundary, crease, link and flip guards. Parent IDs are **lost**; "Bake" mode skips this step ([decimation.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/decimation.js)).
7. **Bottom clamp/snap**, then T-junction repair if decimated (also loses parent IDs for split faces).
8. **Export** binary STL or geometry-only 3MF ([exporter.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/exporter.js)).

**Projections** ([mapping.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/mapping.js)): planar XY/XZ/YZ, cylindrical, spherical, triplanar (normal^4 weights), cubic, outline wrap, and surface-normal for stamps.

**Its own paint** is a split tree per triangle modelled on PrusaSlicer's TriangleSelector ([paintTree.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/paintTree.js)).

### User parameters ([index.html](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/index.html))

| Group | Controls and defaults |
|---|---|
| Relief | height 0.5 mm (slider 0-2), symmetric off, reverse off, invert texture off, smoothing 0-20 (0) |
| Projection | mode (triplanar), transition smoothing 0.5, cap angle 20°, rotate side faces off |
| Transform | size U/V 25 mm, locked; offset -1 to 1; rotation 0-360° |
| Masking | bottom angle 5°, top 0°, brush 10 mm, hardness 50%, fill angle 20°, boundary falloff 0-10 mm (0) |
| Output | edge resolution 1 mm, triangles 750k (10k-20M) |
| Advanced | no downward Z off, snap bottom on, harvest flat faces on (0.005 mm), leave untextured surfaces on |
| Layers | up to 4 ([README](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/README.md)) |

Its "Smart" button picks an edge length from texel size and a triangle budget, clamped to 0.05 mm up to min(5 mm, diagonal/50) ([smartResolution.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/smartResolution.js)).

Triangle caps differ by place: README 10M, subdivision safety cap 16M or 32M, output slider 750k default and 20M max, Smart suggestion at most 2M.

### Worth porting, if anything
- **Candidates to add on top of Orca's tool:** cubic, outline-wrap, planar and stamp projections (not in Orca's projection list); crease mitring and falloff curves if Orca's results prove worse; the Smart resolution heuristic.
- **Not needed:** viewer and shader preview, loaders, exporters, STEP, i18n, browser storage, SpaceMouse, web workers, `paintTree.js` and `exclusion.js` (the slicer has its own painting). Subdivide, regularize, decimate and repair already have Orca counterparts.

### Known limits and quality problems
- **Open:** stretched corners/walls [#163](https://github.com/CNCKitchen/stlTexturizer/issues/163); artifacts on CAD models [#161](https://github.com/CNCKitchen/stlTexturizer/issues/161); stamp snapping [#162](https://github.com/CNCKitchen/stlTexturizer/issues/162); touching parts non-manifold [#148](https://github.com/CNCKitchen/stlTexturizer/issues/148); fixed memory cap [#115](https://github.com/CNCKitchen/stlTexturizer/pull/115); large exports [#129](https://github.com/CNCKitchen/stlTexturizer/pull/129); part colours and extruders lost [#110](https://github.com/CNCKitchen/stlTexturizer/issues/110), [#111](https://github.com/CNCKitchen/stlTexturizer/pull/111).
- **Closed, useful as test cases:** needle triangles causing non-manifold edges [#153](https://github.com/CNCKitchen/stlTexturizer/issues/153); slivers [#46](https://github.com/CNCKitchen/stlTexturizer/issues/46); crash at fine resolution [#50](https://github.com/CNCKitchen/stlTexturizer/issues/50); cylinder seam/axis [#54](https://github.com/CNCKitchen/stlTexturizer/issues/54), [#44](https://github.com/CNCKitchen/stlTexturizer/issues/44); brush bleeding through thin walls [#55](https://github.com/CNCKitchen/stlTexturizer/issues/55); masks scattering after reload [#61](https://github.com/CNCKitchen/stlTexturizer/issues/61).
- **Design notes** ([CONTEXT.md](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/CONTEXT.md)): a few residual non-manifold edges, suspected from decimation and bottom snap; the preview does not mitre creases, so it differs from export; paint restore can fail if the triangle count changes.

## 4. Texture images and their licences

101 images ([presetTextures.js](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/presetTextures.js), [README credits](https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/README.md)).

| Bucket | Count | Terms |
|---|---|---|
| Hero Patterns derivatives | 29 | CC BY 4.0: credit Steve Schoger, link the licence, note conversion to height maps |
| CC0 (ambientCG, Poly Haven) | 11: Bark, Leaves, Pine Bark, Roof Tiles 1-2, Shingles, Straw, Twill 1-2, Wicker 1-2 | Free to ship |
| Filter Forge | 6: Basket, Brick, Bubble, Crystal, Leather 2, Weave 3 | Redistribution terms not checked |
| No credit mark | 55 | No per-image licence or origin |

- The 55 unmarked include **Knurling, Voronoi, the five tyre treads**, Carbon Fiber, Chainmail, Grid, Plus, Isogrid, the weaves and woods, and the mould grains.
- [Commit messages](https://api.github.com/repos/CNCKitchen/stlTexturizer/commits?path=textures&per_page=100) account for 23 of them as later additions by the author with Claude co-authorship (tyre, mould and stone sets described as procedural, plus seven Japandi). About 32 have no stated origin.
- The app says only that the other textures ship with BumpMesh. The repo AGPL may be meant to cover them, but that is unconfirmed.
- **Advice (not legal advice):** ship only Hero and CC0 with attribution, and ask Stefan Hermann about the rest or generate simple patterns procedurally.

**Orca's own height maps** ([44 PNGs on main](https://api.github.com/repos/OrcaSlicer/OrcaSlicer/contents/resources/textures/displacement?ref=main); #14662 described 10, the wiki says 43) have **no licence or origin stated** in the folder or its [commit messages](https://api.github.com/repos/OrcaSlicer/OrcaSlicer/commits?path=resources/textures/displacement&per_page=30). Porting them raises the same question.

A [community Orca plugin pack](https://cloud.orcaslicer.com/p/3a1d3742ac49) says it uses BumpMesh's height maps and states no licence, so it is not evidence of permission.

## 5. Other slicers, forks and plugins

| Project | Kind | Licence | State | Paint |
|---|---|---|---|---|
| [EdgeSlicer #368](https://github.com/aceRage/EdgeSlicer/pull/368) | Port of Orca's tool | AGPL-3.0 | merged 2026-10-07; repo active | remapped spatially |
| [BambuOrca-Studio](https://github.com/chuckkay/BambuOrca-Studio) | Port of Orca's tool | AGPL-3.0 | v1.0.3, 2026-12-15 | not checked |
| [PrusaSlicer-BumpMesh-Fork](https://github.com/NilsN3DP/PrusaSlicer-BumpMesh-Fork/blob/bump-mesh-only/doc/Bump%20Mesh.md) | Native C++ mesh bake, credits BumpMesh | AGPL-3.0 | experimental; last push 2026-08-24 | does not read paint as a mask; effect on existing paint not stated |
| [PrusaSlicer #15335](https://github.com/prusa3d/PrusaSlicer/pull/15335) | Slice-time plus mesh bake | repo AGPL-3.0 | open, conflicts, 2026-04 | merges fuzzy-skin painting into the new tool |
| [BumpMesh plugin #112](https://github.com/CNCKitchen/stlTexturizer/pull/112) | Web app inside an Orca plugin | AGPL repo | closed unmerged; author calls it superseded ([comments](https://api.github.com/repos/CNCKitchen/stlTexturizer/issues/112/comments)) | returns a new object without paint |
| [Fuzzyficator](https://github.com/TengerTechnologies/Fuzzyficator) | G-code post-processor, top surfaces | GPL-3.0 | work in progress; last push 2025-11 | mesh untouched |

PrusaSlicer #15335's description calls its BumpMesh-derived code MIT. That conflicts with BumpMesh's AGPL-3.0-only, so do not rely on that label.


---

# Appendix B: slicer code

# In-slicer surface texture with paint preserved

All local paths are under `SRC` = `/var/home/trolli/Desktop/New Folder/snapmaker-orca-linux-v2/src`.

## 0. Headline: upstream OrcaSlicer already has this, including paint transfer

Port it rather than designing it from scratch.

| Upstream work | What it gives | Link |
|---|---|---|
| #13472, merged 17 May 2026 | Paint kept when a mesh is replaced (cut, split, boolean, reload, replace, simplify, smooth). The PR warns it works poorly after large mesh changes. | https://github.com/OrcaSlicer/OrcaSlicer/pull/13472 |
| #14662, merged 1 Oct 2026 | Texture Displacement: painted height-map layers, adaptive subdivision, bake, UV editor | https://github.com/OrcaSlicer/OrcaSlicer/pull/14662 |
| #16148, merged 12 Oct 2026 | Saves layers, textures and masks in the .3mf | https://github.com/OrcaSlicer/OrcaSlicer/pull/16148 |
| EdgeSlicer #368, merged 7 Oct 2026 | A port of the above into another fork; the closest porting guide | https://github.com/aceRage/EdgeSlicer/pull/368 |

This fork has none of it. A grep of `SRC/libslic3r` and `SRC/slic3r` for `save_painting`, `remap_painting`, `transfer_facet_paint` and `TextureDisplacement` returned nothing.

**How upstream keeps the four paint layers through a bake** (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/slic3r/GUI/Jobs/TextureDisplacementBakeJob.cpp):
- If topology changed, it snapshots supports, seam, colour and fuzzy data, then calls `set_mesh`.
- For each layer, `transfer_facet_paint(base_mesh, old_data, new_mesh)` gives every new triangle the state of the old paint sub-triangle nearest its centroid. It writes this with `set_facet`.
- Texture colours are then merged over the transferred colour paint.
- It deliberately does not use `restore_painting`/`remap_painting`, because that expects the surface within 0.01 mm and relief moves it further.
- `transfer_facet_paint` is in https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TextureDisplacement.cpp.

My inference about quality: a paint border can only be as sharp as one output triangle. Nearest-point lookup from a displaced surface could also bleed paint near sharp edges, thin walls or deep relief. Test this.

**Other upstream facts**
- `remap_painting` (used for other mesh changes) copies paint trees for unchanged faces. For the rest it uses an overlap test with about a 5° normal limit (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/libslic3r/TriangleSelector.cpp).
- The auto triangle budget is 750k. Auto edge length is the bbox diagonal / 250, clamped to 0.05–5 mm (TextureDisplacement.cpp, above).
- The wiki pages disagree on Remesh. The main page says it discards unbaked paint; the Pro page says paint is carried over. https://www.orcaslicer.com/wiki/print_prepare/prepare_texture_displacement and https://www.orcaslicer.com/wiki/print_prepare/prepare_texture_displacement_pro

**Port risks** (first two from the local code and #368, the rest from #368 and the upstream headers)
- `TriangleSelector` has diverged locally: `bake_ramp` (`SRC/libslic3r/TriangleSelector.cpp:671`), deferred cleanup (`:567`) and revision counters.
- Upstream uses Eigen 5 while this fork uses 3.3.7, per the comment in `SRC/libslic3r/TriangleMeshDeal.cpp` near line 107.
- Upstream adds eight texture-mask `FacetsAnnotation` members per volume. These touch constructors, ID asserts, undo serialization, `PrintApply` and 3MF.
- EdgeSlicer gave those masks a separate ID range so G-code model label IDs stay the same.
- EdgeSlicer disables colour mode while any mixed filament is enabled. This matters here, as the gradient paint uses mixed filaments.
- EdgeSlicer ported only the core of #13472. It skipped the cut, split, ObjectList, Mesh Boolean and Simplify call sites.
- EdgeSlicer reports byte-identical G-code for an untextured cube on U1 (apart from the header line). Its GUI was not tested automatically.

**Licences:** stlTexturizer is AGPL-3.0 (https://github.com/CNCKitchen/stlTexturizer), and this fork states AGPL-3.0 in its `README.md`.

## 1. How paint is stored

- Each `ModelVolume` has `supported_facets`, `seam_facets`, `mmu_segmentation_facets` and `fuzzy_skin_facets` (`SRC/libslic3r/Model.hpp:889-898`). `exterior_facets` is at `:905`.
- `FacetsAnnotation` (`Model.hpp:743-809`) wraps a `TriangleSplittingData` with a timestamp. `set()` is at `SRC/libslic3r/Model.cpp:3792`.
- `TriangleSplittingData` (`SRC/libslic3r/TriangleSelector.hpp:273`) holds (original triangle index, bit offset) pairs, a bitstream and `used_states`. Unpainted, unsplit triangles are omitted.
- States are at `TriangleSelector.hpp:20`; extruders are numbered states.
- Each original triangle is a tree of edge-midpoint splits of 1, 2 or 3 sides (`TriangleSelector.cpp:1579`, `:1987`). Leaves keep `source_triangle` (`TriangleSelector.hpp:508`).
- `serialize` is at `TriangleSelector.cpp:2378`, `deserialize` at `:2462`.
- `get_facets_strict` (`TriangleSelector.cpp:2126`) returns leaves without T-junctions. It does not report source triangle IDs here; upstream added an `out_source` argument.
- Every `FacetsAnnotation::get_facets*` call rebuilds a whole selector (`Model.cpp:3733-3774`).
- 3MF uses the per-triangle attributes `paint_supports`, `paint_seam`, `paint_color` and `paint_fuzzy_skin` (`SRC/libslic3r/Format/bbs_3mf.cpp:290-294`, read `:4891-4897`, written `:7132-7162`).
- Undo saves all four (`Model.hpp:1241-1256`).

Data is keyed by face index, so any topology change invalidates it.

## 2. What mesh operations do to paint today

| Operation | Paint | Where |
|---|---|---|
| Simplify | cleared on every volume of the object | `SRC/slic3r/GUI/Gizmos/GLGizmoSimplify.cpp:531-543`, `SRC/slic3r/GUI/Plater.cpp:24008` |
| Subdivision | reset on changed volumes | `SRC/slic3r/GUI/GUI_ObjectList.cpp:5972-5983` |
| Cut | reset | `SRC/libslic3r/CutUtils.cpp:328` |
| Mesh boolean | not carried over (assignments commented out) | `SRC/slic3r/GUI/Gizmos/GLGizmoMeshBoolean.cpp:423-457` |
| Reload from disk | old paint not copied | `Plater.cpp:14224`, `:14515-14522` |
| Replace with STL | **copied by face index, so wrong if topology differs** | `Plater.cpp:14132-14135` |
| Split to parts | reset | `Model.cpp:3030-3037` |
| Split to objects | colour only, and only for multi-part objects | `Model.cpp:2282-2288` |
| Assemble | copy constructor keeps all four | `GUI_ObjectList.cpp:3022`, `Model.hpp:1132` |
| `ModelObject::merge` | paint dropped (new volume from merged mesh) | `Model.cpp:2390-2408` |
| Repair | Windows only; the menu path clears paint first | `SRC/slic3r/GUI/GUI_Factories.cpp:892`, `GUI_ObjectList.cpp:5701`, `SRC/slic3r/Utils/FixModelByWin10.cpp:403` |
| Mirror | only the volume transform changes, so paint stays | `Model.cpp:3117` |

The Replace with STL row matters for the current export/re-import route through BumpMesh.

No mesh-to-mesh paint transfer exists locally. The nearest relatives are the face-index copies above, state remapping on the same mesh (`Model.cpp:3759`), and paint generated from OBJ colours (`Model.cpp:3200-3470`).

## 3. Existing displacement and height-map code

- **Fuzzy skin** moves toolpath points only. The noise value is sampled at (x, y, slice_z) (`SRC/libslic3r/Feature/FuzzySkin/FuzzySkin.cpp:96`, `:138`), and the noise module is chosen at `:41`. Painted areas come from segmentation (`MultiMaterialSegmentation.cpp:2265`, `PrintObjectSlice.cpp:5147`).
- No mesh height-map displacement was found.
- A greyscale PNG decoder exists (`SRC/libslic3r/PNGReadWrite.hpp:35`).

**Lightweight fallback:** add an image-sampling noise type to fuzzy skin. The mesh and paint would not change, and fuzzy painting already selects areas. The limits are that only walls are textured (no tops or bottoms), detail is bounded by layers and point spacing, and the current random point spacing would need to be made regular.

## 4. Mesh libraries

- **libigl** (`/var/home/trolli/Desktop/New Folder/snapmaker-orca-linux-v2/deps_src/libigl/igl/`):
  - `loop` is used by "Subdivision mesh" (`SRC/libslic3r/TriangleMeshDeal.cpp:14`). It moves vertices, so it is wrong for texturing.
  - `upsample.cpp` splits 1 to 4 and writes the children of face i at 4i..4i+3, so parent tracking is free.
  - `decimate` and `qslim` are vendored; I saw no callers, but did not search for them exhaustively.
- **libslic3r:** `its_quadric_edge_collapse` (`QuadricEdgeCollapse.hpp`) takes no face attributes and returns no face map. `ShortEdgeCollapse` is used by the seam placer.
- **AABB queries:** `AABBTreeIndirect.hpp:672` (build) and `:796` (closest point).
- **CGAL 5.4** (`/var/home/trolli/Desktop/New Folder/snapmaker-orca-linux-v2/deps/CGAL/CGAL.cmake:10`): `remesh.h` is included (`MeshBoolean.cpp:21`), but I found no `isotropic_remeshing` call.
- **mcut** is used for booleans.
- I found no in-tree adaptive length-based subdivider for plain meshes. `TriangleSelector`'s splitter works on paint trees.

## 5. Replacing a mesh with undo

Follow the Subdivision apply path (`GUI_ObjectList.cpp:5912` worker, `:5972-5983` apply):
1. Check the volume still holds the mesh the job started from.
2. `take_snapshot` before changing anything.
3. `set_mesh`, `calculate_convex_hull`, `invalidate_convex_hull_2d`, `set_new_unique_id`.
4. Replace `reset_extra_facets()` with the transferred paint through `FacetsAnnotation::set()`.
5. `invalidate_bounding_box`, `ensure_on_bed`, `plater->changed_mesh` (`Plater.cpp:24031`).

Do not call `clear_before_change_mesh`: it wipes paint on every volume. New long jobs could use the `Job` class (`SRC/slic3r/GUI/Jobs/Job.hpp:17`).

## 6. Slicing tolerances (why paint must follow the surface)

- Colour and fuzzy segmentation match painted segments to slice contours within 30° and `50 * SCALED_EPSILON`, about 0.005 mm (`SRC/libslic3r/MultiMaterialSegmentation.cpp:601-603`, projection at `:2063`).
- So displacing only the sliced mesh (`PrintObjectSlice.cpp:81-87`) while paint stays on the original would lose colour.
- A non-destructive variant would have to hand the displaced mesh and matching paint to every consumer:
  - segmentation (`MultiMaterialSegmentation.cpp:1238`, `:2063`)
  - supports (`PrintObject.cpp:4826-4836`)
  - seams (`GCode/SeamPlacer.cpp:800-804`)
  - the print-model copy (`PrintApply.cpp:76-83`)
- The simpler choice is a destructive bake with undo, as upstream does.

## 7. Size limits that matter

- A warning appears above 1,000,000 faces after subdivision (`GUI_ObjectList.cpp:5804-5806`).
- Simplify is suggested at 1,000,000 (`GLGizmoSimplify.cpp:98`).
- Rendering LOD thresholds are 100k and 500k (`SRC/slic3r/GUI/3DScene.cpp:130-131`).
- Undo memory is capped at min(RAM/10, 1 GiB) (`SRC/slic3r/Utils/UndoRedo.cpp:551`).
- BumpMesh caps subdivision at 32M triangles with at least 8 GB of device memory, else 16M (https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/subdivision.js). Its repo summary said 10M; I used the source file.
- Upstream's 750k default is a sensible starting budget.

## 8. BumpMesh notes (for feature parity)

- Pipeline: adaptive edge-length subdivision that tracks parent face IDs, then displacement, then QEM decimation.
- Displacement moves all copies of a vertex identically to stay watertight. It has crease handling, angle masks, a flat bed-contact clamp and an optional no-downward-Z clamp.
- Sources: https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/subdivision.js and https://raw.githubusercontent.com/CNCKitchen/stlTexturizer/main/js/displacement.js

## Recommendation

1. Port upstream #14662 and #16148, using EdgeSlicer #368 as the guide, plus the #13472 core.
2. Test on a model with all four paint types, especially paint borders on deep relief.
3. If paint borders are too coarse, refine triangles along the old paint borders before displacement, or use a parent-face plus barycentric lookup instead of nearest point. This is my suggestion and is untested.
4. If a port is too large for now, the fuzzy-skin image-noise option gives wall-only texture with paint untouched.

## Not verified (appendices)

- All web content was read through WebFetch's summarising model; constants, code behaviour and 'not present' findings were not checked against raw text line by line.
- Nothing was built, run or tested. The effects of the centroid-only paint transfer (loss of partial paint on large untextured triangles, wrong-side pickup on thin walls) are inferences from code reading; no GitHub issue confirming them was found.
- Whether Orca's gizmo bake runs the TextureBake pipeline in Bake mode or Export mode (and so whether parent face IDs are available at bake time).
- TextureDisplacement.hpp says baked colour needs the classic path, while the v2 pipeline header has per-face colour; not resolved.
- Orca's wiki and in-app strings disagree on whether Pro-mode subdivide/remesh keep unbaked texture paint.
- Whether Orca's tool has angle masking for top/bottom faces like BumpMesh's.
- Whether Orca's TextureBake code was derived from BumpMesh; only a structural resemblance and no credit in the files checked. TEXTURE_DISPLACEMENT.md returned 404 on main, and its limitations list was not read.
- Origin and licence of Orca's shipped height maps.
- Origin of about 32 unmarked BumpMesh textures; whether the seven Japandi textures are procedural.
- Filter Forge's terms for redistributing rendered images.
- BumpMesh closed issues roughly #66-#120 and #1-#40 were not all reviewed; closed test-case issues are summarised from titles and short listings.
- Whether Orca's tool compiles cleanly on this fork (dependencies such as CGAL features, Catch2 version, 3MF code differences).
- How ideaMaker (closed source, whose .texture files BumpMesh imports) applies textures was not researched.
- Effect of the NilsN3DP fork's Apply on existing support, seam and colour paint.
- A search summary mentioned an Orca PR #17571 for a cylindrical displacement bug; not opened.
- Nothing was compiled, run or tested; all behaviour is from reading code.
- All upstream OrcaSlicer, EdgeSlicer, wiki and BumpMesh details come from WebFetch or WebSearch summaries produced by a small model, on a moving main branch; long files were only partly covered. Verify against the real source before porting.
- The full bodies of upstream transfer_facet_paint, save_painting and restore_painting were not read verbatim.
- Whether painted borders, seams and supports actually look right after an upstream bake was not tested.
- Porting effort, merge conflicts and whether the upstream code builds against this fork (Eigen 3.3.7, CGAL 5.4, wx version, LSCM parameterisation headers) are unknown.
- EdgeSlicer's licence was not checked, nor were the licences of the individual texture images in stlTexturizer or upstream.
- Which OrcaSlicer release first ships the feature: a search summary said nightlies and releases after 2.4.2; not confirmed.
- Memory use and slicing time at hundreds of thousands to millions of triangles were not measured.
- I did not exhaustively search for callers of libigl decimate, qslim or upsample.
- The absence claim for local paint transfer rests on name-based greps and the listed mesh-change paths; code under an unrelated name could be missed.
