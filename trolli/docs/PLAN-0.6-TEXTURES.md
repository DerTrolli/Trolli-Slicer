# Version order and the plan for 0.6 (decided by the owner on 2026-12-28)

1. Finish the recording of all six slicers and the analysis ([plan](performance/OTHER-SLICERS-PLAN.md)).
2. **0.5.3**: the improvements that come out of it, plus the four options for top and bottom layers. Goal: as fast and as small in memory as the other slicers, or better. Released for Linux and Windows.
3. **0.6.0**: everything of 0.5.3 plus the texture tool below. Written now on branch `texture-0.6`, **not built and not released before 0.5.3 is out**.

## 0.6: OrcaSlicer's texture tool as the base

Base: "Texture Displacement" of OrcaSlicer **2.5.5** (AGPL-3.0, commit of tag `v2.5.5`), because it is finished, fast and has a live preview (tested by a second user). What BumpMesh (CNC Kitchen, AGPL-3.0) does better goes on top. Our small tool of 0.5.0 (`SurfaceTexture`, a dialog without a preview) is replaced once the new one is proven.

| Step | What | Where |
|---|---|---|
| 1 | Core: subdivide, displace, simplify | `libslic3r/TextureDisplacement.*`, `libslic3r/TextureBake/` |
| 2 | Up to 8 layers per part, saved in the project, undo | `Model.*`, `Format/bbs_3mf.cpp` |
| 3 | Tool, live preview, UV pane, picture library, shaders | `GLGizmoTextureDisplacement.*`, `UVEditorCanvas.*`, `TextureLibrary.*`, `Jobs/` |
| 4 | Our own: paint, gradients, supports and seams stay where they were | `PaintTransfer` instead of "nearest triangle" |
| 5 | Fixes and features of BumpMesh that OrcaSlicer does not have | after comparing both sources |

State on 2026-12-28: all five steps are written on branch `texture-0.6`, not built into the program and never seen in a window.

The 85 tests of the relief (78 of OrcaSlicer, 7 of ours; one of OrcaSlicer runs without sharp edges) pass, compiled on their own without the program. So do the 24 tests of the paint transfer (paint stays in place under a relief, cut and split keep the texture layers).

Step 5 in detail. Already in OrcaSlicer's tool, which contains an older BumpMesh: fine triangles only where needed, triangle budget, large flat faces kept, untouched faces kept, nothing below the plate, relief in both directions, one picture like a stamp. Added from BumpMesh: sharp edges (`TextureBakeCrease.*`), faces that stay flat (`within_angle_limits()`), no new overhangs (`no_downward_z`). Repaired: edge fade in the default bake (`EdgeFade`), which OrcaSlicer 2.5.5 ignores.

Left out for now: wrapping along the outline of a part, projection from six sides without blending, turning the side faces around the vertical axis, a picture size that closes without a seam around a cylinder, separate width and height of the picture, a soft brush.

To do before a build:
1. Merge 0.5.3 into this branch.
2. Compile; run `trolli_texture_tests`, `trolli_gradient_tests`, `trolli_print_tests`.
3. No tool used: compare the G-code with 0.5.3.
4. Look at the tool in the test window on the server: paint, preview, UV pane, bake, undo, save and load, German texts.
5. Replace the small tool of 0.5.0.

Rules: files taken over stay as close to the original as possible, so later fixes can be taken over too; every change of ours is marked. No tool used: the same G-code as before.

Before anything is made public: the pictures of OrcaSlicer (44) and about 32 of BumpMesh name no author or licence of their own, see [SURFACE-TEXTURES.md](SURFACE-TEXTURES.md).
