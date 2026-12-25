#pragma once

// Trolli Slicer: presses a grey picture into the surface of a part as a relief (experimental). What it does is that of
// CNC Kitchen's stlTexturizer. The projection from three sides and the fade towards the border follow OrcaSlicer, AGPL-3.0,
// https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/db9ef4684b5d34dbcc57fb919138d56f69090a0b/src/libslic3r/TextureDisplacement.cpp
// (sample_layer_height, box_plane_*, triplanar_weights, patch_boundary_distance).

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "PaintTransfer.hpp"
#include "Point.hpp"
#include "TriangleMesh.hpp"

namespace Slic3r {

class ModelVolume;

// Black is the old surface, white stands out by the whole depth. The picture repeats in both directions.
struct HeightMap
{
    int                  width  = 0;
    int                  height = 0;
    std::vector<uint8_t> pixels; // row by row from the top

    bool  empty() const { return width <= 0 || height <= 0 || pixels.size() != size_t(width) * size_t(height); }
    float at(const Vec2d &uv) const; // 0 to 1. One repeat goes from 0 to 1 in both directions
};

enum class TexturePattern { Ribs, Waves, Knurl, Bumps, Noise, Count };
HeightMap make_texture_pattern(TexturePattern pattern);

struct SurfaceTextureParams
{
    double depth          = 0.4;  // mm
    double tile           = 10.;  // mm, width of one repeat
    double rotation       = 0.;   // degrees
    double edge           = 0.4;  // mm, longest edge of a triangle in the relief
    double fade           = 1.;   // mm, the relief starts this gently at the border of its area
    bool   invert         = false;
    bool   keep_flat_ends = true; // surfaces that lie flat (the bottom, the top) stay smooth
    int    filament       = 0;    // only where this filament is painted, 0 = everywhere
    size_t max_triangles  = 1000000;
};

struct SurfaceTextureResult
{
    enum class Error { None, OpenEdges, NothingInArea, Folded, Cancelled };

    Error                error = Error::None;
    indexed_triangle_set its;             // in the coordinates of the old mesh
    PaintSet             paint;           // everything painted, on the new mesh
    bool                 coarser = false; // stopped at max_triangles
};

// The input is copied, so that the work can be done in another thread. `to_world` gives the millimeters on the bed.
struct SurfaceTextureJob
{
    SurfaceTextureJob(const ModelVolume &volume, const Transform3d &to_world, HeightMap map, const SurfaceTextureParams &params);

    SurfaceTextureResult run(const std::function<bool()> &cancelled = {}) const;

    PaintSource          source;
    PaintTransferOptions paint_options;
    Transform3d          world;
    HeightMap            map;
    SurfaceTextureParams params;
};

} // namespace Slic3r
