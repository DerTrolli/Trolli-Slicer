<!-- Plan written in the night to 2026-12-25 by research agents. It is not a description of what was built: see CHANGELOG.md. -->
# Paint survives a changed mesh: cut, replace/reload, subdivision, surface textures

Planned against `/var/home/trolli/Desktop/New Folder/orca-fork-build/step5`, commit 37c6f806b7. Line numbers are from that commit.
Marks: **[read]** seen in the source. **[measured]** result of the prototype in `/tmp/claude-1000/s/127075739499/scratchpad/plans/paint-proto/`. **[assumed]** not checked.
The prototype is stand-alone C++ (Eigen only). Nothing was compiled inside the slicer, no G-code was sliced, no window was opened.

## 0. Decision

| # | Item | Tonight | Size |
|---|---|---|---|
| 1 | Library `PaintTransfer` + tests | yes | about 450 lines + 350 test lines |
| 2 | Cut tool keeps paint (plane, contour, groove, to parts, connectors) | yes | about 170 lines |
| 3 | Replace with STL / Reload from disk | yes | about 60 lines |
| 4 | Split to parts/objects and "Subdivision mesh" keep paint | yes, small once 1 exists | about 80 lines |
| 5 | Gradient keeps its start and end across a cut ("pins") | yes, LAST, own commit | about 230 lines, touches slicing and preview |
| 6 | Surface texture: library part + tests | yes, experimental | about 600 lines (300 ported) |
| 7 | Surface texture: small window | only if 1 to 4 are green | about 300 lines |
| 8 | Paint through Simplify, mesh repair, mesh boolean | later | see section 9 |
| 9 | Full OrcaSlicer texture tool; texture only while slicing | no | see section 9 |

Order: 1, 2, 3, 4, 6, 5, 7. Every item is its own commit, so a failing one can be left out.

### Corrections to the task text
1. **"Replace with STL copies paint by triangle number onto a different mesh" is no longer true [read].** `Plater.cpp` has `has_same_triangles()` (about 14174) and `notify_paint_dropped()` (about 14185). Today paint is kept for an identical mesh and dropped with a warning otherwise. New is only the transfer in the `else` branch. `trolli/docs/TODO.md` line 81 is out of date.
2. **Bambu Studio 10613 is not good enough to port as it is [read].**
   - It gives each new triangle ONE state, that of the first painted leaf of the old one. A thin line on a big face would colour the whole face.
   - It has a face-tracking fault. `cut_mesh` fills the source list, then calls `triangulate_slice` WITHOUT it. That function deletes degenerate faces by moving the last face into the hole. From then on the list and the faces disagree. We must pass the list in (2.2). With a list shifted by one, 28 to 40 % of the painted area is lost or misplaced **[measured, test I]**.
   - What we take from it: recording the source face at the three places where `cut_mesh` writes a face.
3. **OrcaSlicer 13472 `remap_painting` [read]** paints every small triangle that is touched, so paint grows a little with each cut. It is also slow on big meshes (visited array per painted triangle). We take from OrcaSlicer: `KeepPaint` attribute, `FacetsAnnotation::set_data`, list of call sites, and the exact copy of unchanged faces (16379).

### Sources (all AGPL-3.0)
- Bambu Studio PR 10613, merge ff34a8f317edb67a08a0db101424bb8efc26665c: https://github.com/bambulab/BambuStudio/pull/10613 (`CutUtils.cpp`, `TriangleMeshSlicer.cpp/.hpp`)
- OrcaSlicer PR 13472, 1c0d0b89cc75744af2735f13d11fd69bf1a3feec: https://github.com/OrcaSlicer/OrcaSlicer/pull/13472
- OrcaSlicer PR 16379, 4c3743fab7de3eacecc7e156db5b6d7fb6ffb031 (unchanged faces copied exactly)
- OrcaSlicer PR 16484, d709eb251c432ff7521ff3d12ab5fd1e0ec191ee (paint first, then move the points)
- OrcaSlicer PR 14662, ba361d98823f8991675daf8488937e42578f1db3 (texture displacement); file read at main db9ef4684b5d34dbcc57fb919138d56f69090a0b: https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/db9ef4684b5d34dbcc57fb919138d56f69090a0b/src/libslic3r/TextureDisplacement.cpp
- Local copies: `/tmp/claude-1000/s/127075739499/scratchpad/paint-up/`

---

## 1. Library: `src/libslic3r/PaintTransfer.hpp/.cpp` (new)

Add both to `src/libslic3r/CMakeLists.txt` next to `GradientField.cpp` (about 302).

### 1.1 What is stored today [read]
`FacetsAnnotation::m_data` = `TriangleSelector::TriangleSplittingData`:
- `triangles_to_split`: (face index, first bit), strictly ascending. Unpainted, unsplit faces are left out.
- `bitstream`: per face a tree. One nibble per node, lowest bit first. Bits 0-1: number of split sides. Bits 2-3: special side, or the state of a leaf (3 = more nibbles follow: base 15, value 15 means "one more", result + 3).
- Children are written in REVERSE order (`serialize`: `for (int child_idx = split_sides; child_idx >= 0; --child_idx)`).
- `used_states`: must be right, `prints_in()` and `has_facets()` read it.

Child triangles (`perform_split`), corners a, b, c counted from the special side:
| split sides | children in order 0.. |
|---|---|
| 1 | (a, b, mid(c,b)), (mid(c,b), c, a) |
| 2 | (a, m1, m2), (m1, b, m2), (b, c, m2) with m1 = mid(b,a), m2 = mid(a,c) |
| 3 | special = 0: (a, m01, m20), (m01, b, m12), (m12, c, m20), (m01, m12, m20) |

Which sides to split (`split_triangle`): side i lies opposite corner i. Split all sides longer than the limit. One side: special = that side. Two sides: special = the side that is KEPT. Three: 0.

### 1.2 Interface
```cpp
#pragma once
// Trolli Slicer: carries everything painted on a mesh (colours, supports, seam, fuzzy skin) over to a changed mesh.
#include "TriangleSelector.hpp"
namespace Slic3r {
class ModelVolume;

struct PaintTransferOptions {
    double min_edge     = 0.025; // mm; the brush stops at 0.05. In the units of the vertices given
    double max_distance = 0.3;   // mm, only without parents: how far the new surface may be from the old one
    double max_angle    = 45.;   // degrees, only without parents
    int    max_nodes_per_face = 400000;
    std::function<void()> throw_on_cancel;
};

// The four sets of paint of a part and the mesh they belong to. A copy: the part may change afterwards.
class PaintSource {
public:
    // `to_common` maps the mesh to the coordinates the new mesh is in. The order of the corners stays as painted, also
    // when the map mirrors: the stored trees count from the corners.
    PaintSource(const ModelVolume &volume, const Transform3d &to_common = Transform3d::Identity());
    bool empty() const;   // nothing painted at all
    ...
};

struct PaintSet { TriangleSelector::TriangleSplittingData supports, seam, colors, fuzzy; };
struct PaintTransferStats { std::array<double, 4> area_before{}, area_after{}; bool truncated = false; };

// parents: for each new face the old one it lies in, -1 = new surface that stays unpainted. nullptr: look for the old
// surface next to each new face.
PaintSet transfer_paint(const PaintSource &source, const indexed_triangle_set &mesh, const std::vector<int> *parents,
                        const PaintTransferOptions &options = {}, PaintTransferStats *stats = nullptr);
void     apply_paint(ModelVolume &volume, PaintSet &&paint);              // set_data on the four annotations

// Joins paint of meshes that were appended with its_merge: exact, only the face numbers move.
void     append_paint(TriangleSelector::TriangleSplittingData &to, const TriangleSelector::TriangleSplittingData &from, int first_face);
}
```
`Model.hpp`, class `FacetsAnnotation`, next to `set()`:
```cpp
void set_data(TriangleSelector::TriangleSplittingData &&data) { m_data = std::move(data); this->touch(); }
```

### 1.3 Method
Working code: `paint-proto/paint_transfer.hpp` (functions `split_children`, `Src`, `clip_area`, `Tree::run`, `transfer`). Port it, replace the stand-ins:

| Prototype | In libslic3r |
|---|---|
| `Bvh` | `AABBTreeIndirect::build_aabb_tree_over_indexed_triangle_set` + `traverse(tree, intersecting(box), fn)`; fn gets the NODE and must return true |
| `std::thread`, atomic chunks | `tbb::parallel_for` over fixed chunks of 4096 faces, results joined in chunk order (same result for any number of threads **[measured]**) |
| `Data` | `TriangleSplittingData`, set `used_states[state] = true` for every written leaf, also 0 |

Per new face and per paint kind:
1. No parent (-1), or parent unpainted: write nothing.
2. Parent has the same three corners in the same order (exact float compare): copy its bits.
3. Otherwise collect the old leaves that touch the face. Walk down the old tree and skip branches whose box does not touch the box of the new face. **Needed:** without this, one large painted face replaced by many small ones reads all its leaves for each of them.
4. Project the leaves into the plane of the new face, clip them (convex, double), sum the area per state. Pieces thinner than 0.0002 mm do not count (float noise of the cut).
5. One state only: a leaf. Else split sides longer than `min_edge` and go on with the leaves that touched. No side left to split: the state with the largest area.
6. A face that ends as one leaf with state 0 is not written.

Without parents: candidates come from the tree, box enlarged by `max_distance`. Drop old faces whose normal is more than `max_angle` away (keeps the back of a thin wall apart) and leaves that lie wholly beyond `max_distance` on one side. Area not covered by any old leaf counts as unpainted.

Differences the port must handle:
- **Check the parent.** In debug builds assert that the centre of each new face is within 0.01 mm of the plane of its parent.
- **`int` overflow:** the start bit is an `int`. If the joined stream passes 1.5e9 bits, repeat with `min_edge = 0.05`; if still too long, give up and report "dropped".
- **Budget:** if the whole result has more than 40 million nodes, repeat with `min_edge = 0.05` and set `truncated`.
- **Damaged stream:** a nibble read past the end drops that face only (as the prototype does).
- **`min_edge` and scale:** vertices given in world scale need nothing. For plain mesh coordinates divide by the largest column length of the matrix.
- Do not go through `TriangleSelector` for writing: its constructor computes neighbours of the whole mesh, once per paint kind.

### 1.4 Results of the prototype [measured, this PC]
Area per state, old against new:

| Test | Result |
|---|---|
| Tilted cut of a painted cube, `min_edge` 0.025 | 0.1 mm line +0.10 %, disc 0.00 %, 0.5 mm line 0.00 % |
| Same, `min_edge` 0.05 | 0.1 mm line -0.53 %; the worst single cut in a chain +14.6 % (line edge moves up to one cell), hence 0.025 |
| 8 cuts in a row, 0.025, last step against the one before | -0.01 % |
| Middle of the 0.1 mm line after 1 and after 8 cuts | no gap in any of the 1500 and 562 test points |
| Mirrored and stretched part, cut | -0.03 %, +0.01 %, -0.01 % |
| Thin wall 0.4 mm, search reach 0.5 mm, front painted | area unchanged, nothing on the back |
| Cylinder 24 sides replaced by 96 (0.086 mm apart) | reach 0.05: 55 % lost; reach 0.1 and 0.2: +0.3 %. Hence 0.3 mm |

Time, 1 thread / 3 threads:

| Case | Time |
|---|---|
| Cut of 749,088 painted triangles | 62 ms / 46 ms (239,780 faces copied, 2,404 worked out) |
| Replace by another mesh of 749,000 triangles | 3.2 s / 1.3 s |
| 12 large painted faces subdivided to 786,432 | 0.35 s / 0.13 s |
| The same without parents | 0.51 s / 0.21 s |

Honest limits:
- A 0.1 mm line is two to four cells wide. On a face that gets new triangles its area can move by several percent (up to -5 % in the replace test at 0.025). It stays closed, but it is not exact.
- The 8-cut result was 9.6 % below fresh painting for the 0.1 mm line, because the painted original was itself 12 % too thin. That is brush resolution, not the transfer.
- Paint data grows along borders: 972 k to 1,169 k bits in one cube test, up to double when a whole painted model is re-meshed (9.9 to 19.0 million bits).

---

## 2. Cut tool

### 2.1 Why paint is dropped today [read]
`Cut::perform_with_plane()` begins its loop with `volume->reset_extra_facets();` because paint is stored by face number and the cut makes new faces. The reason is valid, so the reset stays for the case without the option.

### 2.2 `TriangleMeshSlicer.cpp/.hpp`
```cpp
void cut_mesh(const indexed_triangle_set &mesh, float z, indexed_triangle_set *upper, indexed_triangle_set *lower,
              bool triangulate_caps = true, std::vector<int> *upper_sources = nullptr, std::vector<int> *lower_sources = nullptr);
```
- Facet above / below the plane: next to `upper->indices.emplace_back(facet);` and the lower one push `facet_idx`.
- Lambda `new_face`: capture the lists and `facet_idx`; push only when the face is really added (`its != nullptr && i != j && i != k && j != k`).
- **`triangulate_slice` gets a parameter `std::vector<int> *sources`.** In the degenerate branch:
```cpp
// Remove degenerate face.
f = its.indices.back();
its.indices.pop_back();
if (sources) { (*sources)[i] = sources->back(); sources->pop_back(); }
```
- After the caps are added: `if (sources) sources->resize(its.indices.size(), -1);` (caps are only appended; `its_compactify_vertices` does not touch the face order).
- With null pointers the function does the same as before.

### 2.3 `CutUtils.hpp/.cpp`
- `ModelObjectCutAttribute`: append `KeepPaint` at the END.
- `perform_with_plane()`: before the loop's reset, `std::optional<PaintSource>` only if `m_attributes.has(KeepPaint) && volume->is_model_part()` and something is painted. Then the reset as before.
- `process_volume_cut` gets two optional source lists and hands them to `cut_mesh`.
- `process_solid_part_cut` passes source + list to `add_cut_volume`.
- Coordinates: the source is built with `invert_cut_matrix * instance_matrix * volume_matrix`, the matrix used for the mesh that is cut. The transfer runs on `mesh.its` BEFORE `mesh.transform(cut_matrix)`. These are world-scale millimetres, so `min_edge` needs no scaling. Mirrored parts: `mesh.transform(..., true)` swaps corners 1 and 2, the source keeps the painted order, the general path handles it **[measured, test H]**. Unmirrored faces that were not cut are copied bit by bit.
- `add_cut_volume`: `apply_paint(*vol, ...)` after `object->add_volume(mesh)`. `center_geometry_after_creation` only moves points.
- `merge_solid_parts_inside_object`: before `mesh.merge(m)` remember `int(mesh.its.indices.size())`, call `append_paint` for all four kinds, after `add_volume(mesh)` `apply_paint`. `its_merge` appends, so this is exact. Do it only if at least one part is painted.
- **Inner `Cut` objects need the flag:**
  - Lambda `cut` in `perform_with_groove`: `Cut cut(object, m_instance, cut_matrix);` uses the default attributes. Pass default + `KeepPaint` when set.
  - `perform_by_contour` copies volumes, so paint of the preview model comes along by itself. If the flag is OFF, call `reset_extra_facets()` on the copies, otherwise nothing changes for the user who switched it off.
- `ModelVolume::split`: see 4.1; `PartSelection` calls `volumes[id]->split(1)`.
- Connectors, dowels, modifiers: stay as they are, never painted by this.

Not solved, as today: a merge after contour or groove cut loses different filaments of the single parts (`new_volume` gets no config). Fix possible: write each part's own filament as state onto its unpainted faces. It changes unpainted models, so leave it and note it in TODO.

### 2.4 Window (`GLGizmoCut.cpp/.hpp`)
- Member `bool m_keep_paint{ true };`, read from the app config when the tool opens, written when clicked.
- Below "Cut to parts" (about 3008): checkbox "Keep paint", shown only if a part of the object is painted. The existing `disabled_begin` block must be closed first, because it greys out for connectors and grooves.
- `PartSelection` constructor (2036) builds its model with `Cut cut(mo, instance_idx_in, cut_matrix);`. Give it a `bool keep_paint` and pass default + `KeepPaint`. Changing the checkbox while a contour selection is active must reset the selection.
- Groove preview (about 2560 to 2577) needs no paint: leave the flag out, it runs while dragging.
- `perform_cut` (about 3608): `only_if(m_keep_paint, ModelObjectCutAttribute::KeepPaint)`.
- Undo: the "Cut by Plane" snapshot already covers it.

---

## 3. Replace with STL, Reload from disk (`Plater.cpp`)

Both places, inside the existing `else` branches (about 14255 and 14672):
```cpp
} else {
    // anchors as before
    if (keep_paint_on_mesh_change())
        report = transfer_paint_to(*old_volume, *new_volume);   // new static helper
    notify_paint_...(...)
}
```
Helper:
- Source in the coordinates of the new mesh: `new_volume->get_matrix().inverse() * old_volume->get_matrix()`. Take the matrices here, after the unit conversion.
- `min_edge` and `max_distance` divided by the largest column length of `new_volume->get_matrix()`.
- **Reload:** paint that the file brings along keeps precedence, per kind, as in the identical-mesh branch. Apply only the kinds that are empty.
- **Moved model:** `mesh_offset` differs if the new file was exported at another position. Replace corrects this with `translate(...)`. Reload copies `old_volume->source.mesh_offset` instead **[read]**, so the matrices can disagree by a shift there. 
- **Inches/metres:** `convert_from_imperial_units()` and `convert_from_meters()` set the offset of the new part to 0 **[read for inches]**, so the matrices disagree there too.
- For both cases: if less than 98 % of the painted area is found, try once more with the two bounding box centres aligned (rotation and scale from the matrices) and keep the better result. A second try costs at most the time of the first.
- Notification texts:
  - 98 % or more found: no message.
  - Less: "The new mesh differs from the old one. %1% %% of the painted area was carried over, the rest was removed. Use Undo to go back."
  - Nothing found: the present text.
- `area_before/after` come from the stats, summed over the four kinds.
- Update the stale line 81 of `trolli/docs/TODO.md`.

The transfer can take a few seconds on a big mesh. Both functions already run under a busy cursor or busy info window.

---

## 4. Split and Subdivision

### 4.1 Split
- `its_split` in `MeshSplitImpl.hpp` collects `facets` per piece in the order it writes them. Add an optional `std::vector<std::vector<int>> *sources` and push `facets`. `TriangleMesh::split(std::vector<std::vector<int>> *sources = nullptr)` passes it on. `flip_triangles()` there changes corner order only.
- `ModelVolume::split(unsigned int max_extruders, bool keep_paint = false)`: build `PaintSource` before `set_mesh`. Compute the paint of each piece BEFORE `set_mesh(std::move(mesh))` or the constructor take the mesh and centre it, then `apply_paint`. Pieces are unchanged faces, so nearly everything is copied.
- Callers: `PartSelection` (value of the checkbox), `GUI_ObjectList.cpp` 2878 (preference).
- `ModelObject::split` (Model.cpp about 2190): for one-part objects the same with `sources`. Beware: pieces with fewer than 3 faces are skipped, keep the source lists in step. For several parts only colours are copied today; copy the other three as well under the preference.

### 4.2 "Subdivision mesh"
- `igl::loop` writes the four children of face i at 4i to 4i+3 **[read, `deps_src/libigl/igl/loop.cpp`]**: with corners 0, 1, 2 and midpoints 3 = (0,1), 4 = (1,2), 5 = (2,0) they are (0,3,5), (1,4,3), (3,4,5), (4,2,5). And `TriangleMeshDeal` removes duplicate faces first, so parents must be counted on the cleaned mesh.
- The children move while they are made (Loop smooths). So: build the un-moved midpoint mesh with the same numbering, transfer onto that with parents, then use the numbers on the smoothed mesh. For the un-moved mesh take the face list igl returns and set each midpoint vertex to the middle of its edge. Add a test that compares the corners.
- Apply step (`GUI_ObjectList.cpp` about 5987): replace `reset_extra_facets()` by `apply_paint` if the preference is on. The paint is computed in the worker thread from a `PaintSource` taken on the UI thread at the start. If a paint timestamp changed meanwhile, drop the result as for a changed mesh.
- Menu text "(Lost color)" only when the preference is off.

---

## 5. Gradient keeps its start and end across a cut ("pins")

### 5.1 The problem [read]
A lock ("anchor") stores only the DIRECTION. Start and end are worked out from the present extent of each connected painted patch (`gradient_lines()` in `GradientField.cpp`). After a cut each half is shorter, so each half would run through ALL colours again. Two glued halves would not match.

### 5.2 Storage
One more kind of item in the same string, next to the anchors:
`p<filament>:gx,gy,gz,c,ax,ay,az`
- t(p) = g . p + c in mesh coordinates, 0 = start, 1 = end of the line it was cut from.
- a = a point on the patch it belongs to.
- **Old versions skip it:** `parse_anchors` reads an `int` first and fails on "p" **[read]**. No new 3MF key (an unknown key would go to `config.set_deserialize`), no change to Undo data.
- But every place that does parse, change, format would DROP pins. All of them must carry them over with a new helper `MixedGradient::keep_pins(new_text, old_text, filter)`:

| Place | What to do with pins |
|---|---|
| `GradientField.cpp` `lock_gradients` (line 323, runs often) | keep those of filaments in use |
| `GradientField.cpp` `transformed_gradient_anchors` | map: g' = M^-T g, c' = c - g' . translation, a' = M a. Needs the full Transform3d, add an overload |
| `Model.cpp` 3823 `remap_gradient_anchors` | new filament number |
| `GLGizmoMmuSegmentation.cpp` 1042 "Re-align gradient" | drop those of this filament (starts anew, wanted) |
| `GLGizmoMmuSegmentation.cpp` 1542 | new filament number |
| `bbs_3mf.cpp` 4946 | keep, after checking all numbers are finite |

Centring moves the mesh after `add_volume` and in `split`. Take the shift as (first vertex after - first vertex before) and apply c' = c - g . shift, a' = a + shift.

### 5.3 Making pins
Only in the cut, only with `KeepPaint` and `cut_continue_gradients`:
1. Before the cut: for each gradient filament of the object compute `gradient_pieces` and `gradient_lines` in world coordinates (the same frame as `instance * volume`), exactly as the slicer does. An existing pin passes its own range on, so chained cuts and grooves keep the first range.
2. After paint has arrived on a new part: for each new connected piece find the old piece whose surface is nearest to one of its points, take that line's direction, lo, hi: g = direction / (hi - lo), c = -lo / (hi - lo).
3. A part assigned to the gradient as a whole gets one pin.
4. libslic3r does not know which filaments are gradients: pass the list of ids from the window into `Cut` (setter `set_gradient_filaments`), from the same rule that `lock_gradients` uses.

### 5.4 Using pins
- `GradientPieces` gets `std::vector<std::optional<Pin>> pins`, one per piece, filled in `gradient_pieces()`: a pin fits if its point lies within 0.1 mm of the piece and all points of the piece have t between -0.02 and 1.02.
- `GradientLine` gets `bool pinned = false`. In `gradient_lines()`: map the pin with the part's matrix. If its direction is within 1 degree of `direction`: lo, hi from the pin. If the piece is flat and the pin lies in its plane: also `line.direction`. Else ignore the pin.
- A pinned piece is never a "speck", even if less than 1 mm is left of it.
- All parts assigned to a gradient form ONE line: use the pin only if every such part has one and they agree within 0.02 mm. Otherwise ignore.
- More than 48 lines: one common range as today, pins unused.
- **`PrintObjectSlice.cpp` `plan_mixed_layers` (about 4783) narrows the range to what is printed. Not for pinned lines:**
```cpp
const GradientLine &line = lines[line_id];
if (line.pinned) {
    lo = line.lo;
    hi = line.hi;
} else if (course.upright() && direction.z() > 0.) { ... as before
```
- `GradientPreview.cpp` `object_ramps`: the two places that clamp to the bed (`from_bed ... std::max(..., 0.)`) must skip pinned lines, also in the single-line case, where the range comes from `ranges[i]`.

**Self-healing:** painted further, turned to "always from the bed", erased or re-aligned: the pin does not fit any more and the line runs as today. Without pins in the text every branch is the old one, so G-code is the same.

Risk: middle. Slicing code, two consumers that must agree. If the tests in 8.4 are not green by the morning, leave out 5.3 (no pins are ever made) and keep the rest.

---

## 6. Surface texture, library part (experimental)

New `src/libslic3r/SurfaceTexture.hpp/.cpp`:
```cpp
struct SurfaceTextureParams {
    double depth = 0.4;         // mm, 0.05 to 2
    double tile  = 12.5;        // mm, width of one repeat, 1 to 200
    double rotation = 0.;       // degrees
    bool   invert = false;
    double edge  = 0.4;         // mm, wanted triangle size on the textured area, 0.15 to 2
    double fade  = 1.0;         // mm, depth runs out towards the border of the area
    enum class Area { Everything, PaintedFilament, PaintedFuzzy } area = Area::Everything;
    int    area_filament = 0;
    bool   keep_flat_ends = true;   // bottom and top faces stay smooth
    int    max_triangles = 750000;
};
struct SurfaceTextureResult { TriangleMesh mesh; PaintSet paint; std::string error; bool limit_reached = false; };
SurfaceTextureResult apply_surface_texture(const ModelVolume &, const Transform3d &to_world, const png::ImageGreyscale &, const SurfaceTextureParams &, std::function<bool(int)> progress);
```
Steps:
1. Refuse meshes with open or non-manifold edges (check as in `TriangleMeshDeal.cpp`), message "Please repair it first."
2. Work in world scale: vertices times the linear part of `to_world`, back at the end. Mirrored: flip normals.
3. Mark the faces of the area. With paint as area: every face that has that paint anywhere.
4. Subdivide with parents: port `subdivide_mesh_adaptive` (upstream file lines 3964 to 4552). It is self-contained: longest-edge bisection, both neighbours of an edge split together, so no cracks; `out_source` gives the parent. Take the length criterion and the border band only. Leave out height-driven refinement, colour mode and `split_multi_crossings`: about 250 lines.
5. **Transfer the paint now, with parents, while the surface is still flat.** From here on only points move, face numbers stay.
6. Heights: `triplanar_weights`, `box_plane_*`, `UVTransform` (tile, rotation, aspect) and bilinear sampling with wrap-around, upstream lines 55 to 118, 752 to 812, 2163 to 2348. Triplanar only.
7. Weight per point: 0 where a face outside the area touches it, else min(1, distance to the border / fade) (`patch_boundary_distance`, 2524).
8. Move along `texture_displacement_vertex_normals` (2499). At the rim of the area use the normal of the area's own faces (upstream does so, or the rim flares out).
9. Points below the old lowest point go back up to it.
10. Check: same number of open edges (0), no face turned by more than 90 degrees in more than 0.1 % of the cases, else an error and nothing changes.

Triangle numbers, calculated for ideal triangles (2.3/edge² per mm²): 100 cm² at 0.4 mm = about 144,000; at 0.2 mm = about 577,000. Bisection makes uneven triangles, so expect more.
Image: `png::decode_png` into `ImageGreyscale` **[read]**: PNG, 8 bit grey only. It returns false for every other PNG **[read]**, and it never frees its libpng structures on that path. Convert other pictures to grey through `wxImage` in the window.
Patterns that ship: only ones we generate ourselves (waves, knurl, noise). Licences of the CNC Kitchen and upstream pictures were not cleared.

What prints differently, and should be said in the window:
- Support enforcers on a textured wall may start supports under small bumps. Tree supports see the real relief as overhangs.
- Fuzzy skin on top blurs the texture.
- Relief finer than the line width (0.42 mm) or the layer height is lost. Arachne varies the line width in thin relief, classic walls keep the width and leave gaps. Neither was tried.
- Gradients: the painted patches keep their connections; the range grows by at most the depth at both ends.

## 7. Surface texture, smallest window
- Shown only if the preference "Surface texture (experimental)" is on. Entry in the object and part menu next to "Subdivision mesh" (`GUI_Factories.cpp` 2002).
- A plain dialog, no 3D tool: pattern or PNG file, size of one repeat, depth, rotation, invert, triangle size, area, "Apply". Below it the expected number of triangles.
- No live picture on the model. Result is seen after Apply, Undo goes back. One Undo step.
- Runs like `ObjectList::smooth_mesh()` (5801 to 6005): job list on the UI thread, worker, `CallAfter`, look up by object id, check `mesh_ptr()`, snapshot, `set_mesh`, `calculate_convex_hull`, `invalidate_convex_hull_2d`, `set_new_unique_id`, `apply_paint`, `ensure_on_bed`, `changed_mesh`. Do not call `clear_before_change_mesh` (wipes the paint of all parts).
- Give it its own thread member, or generalise `m_smooth_mesh_thread`: only one of the two may run.

---

## 8. Tests

New `tests/libslic3r/test_paint_transfer.cpp` and `test_surface_texture.cpp`. **They must be added to `tests/libslic3r/CMakeLists.txt` AND to `trolli/tools/tests/native/CMakeLists.txt`**: the build server runs only the second list (`trolli_gradient_tests`), a failing test stops the build **[read]**. `mini_catch` has a small part of Catch2; use only macros that `test_gradient_field.cpp` uses.

### 8.1 Library
Always compare through the REAL `TriangleSelector` (deserialize, `get_facets(per_state)`), so that a mistake in our reading AND writing is found:
1. `deserialize(result)` then `serialize()` gives the same bits (split geometry and order right).
2. Identity: same mesh, identical data. States 1, 2, 3, 17, 18, 33, 120.
3. Tilted cut of a cube with 0.1 mm line, disc, 0.3 mm band, state 40: area per state within 2 % (line 10 %), points on the middle of the line still painted.
4. 8 cuts in a row: no state disappears, disc within 0.5 %.
5. Caps (parent -1) have no paint.
6. Mirrored and unevenly scaled part.
7. Degenerate faces: plane through vertices and within 0.0001 mm of them; every parent plane contains its new face.
8. Without parents: other triangles of the same cube; cylinder 24 to 96 sides; thin wall painted on one side; model moved 50 mm away gets nothing.
9. 1 thread and all threads give the same bits.
10. 749,000 triangles: print the time, fail above 20 s.
11. Damaged stream: no crash.
12. `append_paint`: both parts as before.

### 8.2 Cut
On `Cut` directly with a painted cube: plane; parts; contour; one and three grooves; connectors with dowels; two parts with different paint. Each with `KeepPaint` on (areas) and off (all four empty, mesh identical to before).

### 8.3 Replace / reload
The helper is static in `Plater.cpp`. Put its core into `PaintTransfer.cpp` so that it can be tested without a window. Inches; shifted file; rotated part.

### 8.4 Pins
Colours at the same model point before and after: cut a cube with an upright, a tilted and a flat gradient; compare `s_at()` for 100 points, tolerance 0.01. Repaint, re-align, second cut, 3MF save and load, reading by the old `parse_anchors`.

### 8.5 G-code on the build server
- Files without a cut, old and new build: byte-identical (unpainted, painted, gradient cubes).
- A painted model cut and saved: colours at the seam of both halves with `trolli/tools/tests/measure_colour_share.py`.

### 8.6 By hand in the test window
Cut a painted Benchy in all three ways, look at the seam; Undo; Replace with the re-exported STL; save and reopen.

---

## 9. Not now, with reasons
- **Simplify, repair, boolean (`clear_before_change_mesh`)**: no parents, the surface moves by more than the reach, and repair may turn faces round. Possible later with the search version. Keep the present warning.
- **The whole OrcaSlicer texture tool**: about 30,000 lines, eight extra mask objects per part, changes object ids, Undo and project files. Its default path reduces triangles and so loses the parents.
- **Texture only while slicing**: colours, supports, seam and slicing would each need the moved mesh.
- **Height-driven refinement, sharp steps, unwrapping**: after the first prints show whether the simple version is good enough.
- **Repair after a cut (Windows only, `HAS_WIN10SDK`)**: does not apply on Linux.

## 10. Interactions
| Part | Effect |
|---|---|
| Gradients, Local-Z | See ordinary paint. Only pins change anything there |
| Solid body (`color_core`) | Reads the same paint. The cut face is unpainted and shows the part's own filament. No change to its code |
| Arachne, classic walls | None from the transfer; for textures see 6 |
| Tree supports | Painted enforcers and blockers survive the cut; the cut face has none |
| Prime tower | None directly. Two halves with all colours need as many changes per layer as before |
| Print steps | The parts are new objects with new ids, so everything is sliced again, as after a cut today |

## 11. Settings
All are program settings (app config), none goes into a profile or into G-code. No print step depends on them.

| Key | Default | Where |
|---|---|---|
| `cut_keep_paint` | on | cut window |
| `cut_continue_gradients` | on | cut window, if a gradient is painted |
| `keep_paint_on_mesh_change` | on | Preferences, near "Auto arrange plate after cloning" |
| `experimental_surface_texture` | off | Preferences |

Default "on" for the first three departs from the rule "new behaviour is off". Reasons: losing paint is the loss of the user's work and the owner asked for it; it only acts on painted parts and during these actions; Undo goes back. A model that is not cut, replaced, split or subdivided gives the same G-code. The person who merges can turn it round in one place: `AppConfig::set_defaults()`.
