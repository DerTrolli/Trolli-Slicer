#pragma once

// Trolli Slicer: carries everything painted on a mesh (supports, seam, colours, fuzzy skin, areas of textures) over to a changed mesh.
// Paint is stored by triangle number and as a tree of splits inside each triangle, so it only fits the mesh it was painted
// on. Here the painted areas themselves are carried over: exactly for triangles that did not change, by area for the rest.
// Ideas from two other slicers, both AGPL-3.0: the cut remembers the source of each triangle (Bambu Studio,
// https://github.com/bambulab/BambuStudio/pull/10613), unchanged triangles are copied (OrcaSlicer,
// https://github.com/OrcaSlicer/OrcaSlicer/pull/13472 and 16379).

#include <array>
#include <functional>
#include <vector>

#include "Point.hpp"
#include "TextureDisplacement.hpp"
#include "TriangleMesh.hpp"
#include "TriangleSelector.hpp"

namespace Slic3r {

class ModelVolume;

// The kinds of paint of a part: supports, seam, colours, fuzzy skin, and behind them the areas of its texture layers.
constexpr size_t FIRST_TEXTURE_PAINT = 4;
constexpr size_t PAINT_KINDS         = FIRST_TEXTURE_PAINT + TEXTURE_DISPLACEMENT_MAX_LAYERS;
using PaintSet = std::array<TriangleSelector::TriangleSplittingData, PAINT_KINDS>;

struct PaintTransferOptions
{
    // Lengths in the units of the vertices given.
    double                min_edge     = 0.025; // edges of the paint are followed down to triangles of this size, twice that in very detailed triangles; the brush stops at 0.05
    double                max_distance = 0.3;   // only without parents: how far the new surface may be from the old one
    double                max_angle    = 45.;   // degrees, only without parents: keeps the two sides of a thin wall apart
    bool                  fill_gaps    = false; // only without parents: the new surface is all old surface, so nothing of it is left open
    bool                  old_normals  = false; // only without parents: the direction of a new triangle is that of the old surface next to it
    int                   max_nodes_per_face = 2000000;
    std::function<void()> throw_on_cancel;
};

struct PaintTransferStats
{
    std::array<double, PAINT_KINDS> area_before{}; // painted area of each kind
    std::array<double, PAINT_KINDS> area_after{};
    bool                  truncated = false; // so much detail that some edges are coarser than asked for
};

// The paint of a part and the mesh it belongs to. A copy: the part may change afterwards.
class PaintSource
{
public:
    // `to_common` maps the mesh to the coordinates the new mesh is in. The order of the corners stays as painted, also when
    // the map mirrors: the stored trees count from the corners.
    explicit PaintSource(const ModelVolume &volume, const Transform3d &to_common = Transform3d::Identity());
    PaintSource(indexed_triangle_set mesh, const PaintSet &paint);

    bool empty() const;            // nothing is painted
    void drop(size_t kind) { m_kinds[kind] = Kind(); }
    void drop_textures() { for (size_t i = FIRST_TEXTURE_PAINT; i < PAINT_KINDS; ++i) this->drop(i); }
    void translate(const Vec3f &shift);
    const indexed_triangle_set &mesh() const { return m_mesh; }
    bool mirrored() const { return m_mirrored; }

    struct Node
    {
        int     child;   // the first of sides + 1 children in a row
        int16_t state;   // of a leaf
        uint8_t sides;   // number of split sides, 0 = leaf
        uint8_t special; // the corner the children are counted from
    };
    struct Kind
    {
        std::vector<int>  root;  // of each triangle, -1 = not painted; empty = nothing painted at all
        std::vector<int>  first; // its first bit
        std::vector<int>  last;  // behind its last bit
        std::vector<Node> nodes;
        std::vector<bool> bits;

        bool   empty() const { return root.empty(); }
        bool   parse(size_t &bit, int node, int depth);
        double painted_share(int node) const; // of the area of the triangle
    };
    const std::array<Kind, PAINT_KINDS> &kinds() const { return m_kinds; }

private:
    void load(const std::array<const TriangleSelector::TriangleSplittingData *, PAINT_KINDS> &paint);

    indexed_triangle_set m_mesh;
    std::array<Kind, PAINT_KINDS>  m_kinds;
    bool                 m_mirrored = false;
};

bool has_paint(const ModelVolume &volume);

// The paint of `source` on another mesh. parents: for each new triangle the old one it lies in, -1 = new surface that stays
// unpainted, except where a painted old triangle lay at the very same place that is no parent. nullptr: looks for the old surface next to each new triangle.
PaintSet transfer_paint(const PaintSource &source, const indexed_triangle_set &mesh, const std::vector<int> *parents,
                        const PaintTransferOptions &options = {}, PaintTransferStats *stats = nullptr);

// For a mesh whose surface was moved away from the old one by a texture, with other triangles: every point gets the paint of
// the place on the old surface it is closest to, so walls of the relief have the paint of the line they stand on.
PaintSet transfer_paint_to_relief(const PaintSource &source, const indexed_triangle_set &relief, PaintTransferOptions options = {},
                                  PaintTransferStats *stats = nullptr);

// Default options for meshes in the coordinates of this part, which may be scaled.
PaintTransferOptions paint_transfer_options(const ModelVolume &volume);

// Replaces all kinds of paint of a part.
void apply_paint(ModelVolume &volume, PaintSet &&paint);

// Everything of the texture tool but the painted areas and the UV map, for a new part made from `from`.
void copy_texture_layers(const ModelVolume &from, ModelVolume &to);
bool same_texture_layers(const ModelVolume &a, const ModelVolume &b);

// Joins the paint of meshes that were joined with its_merge(). Exact, only the triangle numbers move.
void append_paint(TriangleSelector::TriangleSplittingData &to, const TriangleSelector::TriangleSplittingData &from, int first_face);
void append_paint(PaintSet &to, const ModelVolume &from, int first_face, bool textures = true);

// For a part that takes the place of another one, with a mesh of its own. The surfaces are compared at the place the
// matrices of both parts say; if they do not fit there and have the same size, once more with the centres of both meshes put together. Kinds of
// paint that `to` already has stay as they are. Returns the share of the painted area that arrived, 1 if there was none.
double carry_paint_over(const ModelVolume &from, ModelVolume &to);

// For a part whose mesh was replaced by a simplified one. `source`: its paint and mesh before that. The surface moved a
// little, so this looks further around. Replaces the paint of the part and returns the share of the painted area.
double carry_paint_to_simplified(const PaintSource &source, ModelVolume &volume);

} // namespace Slic3r
