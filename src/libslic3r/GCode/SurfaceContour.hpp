#ifndef slic3r_GCode_SurfaceContour_hpp_
#define slic3r_GCode_SurfaceContour_hpp_

// Trolli Slicer: "Smoother slopes". The nozzle follows the model within a layer on surfaces that face up (Z anti-aliasing,
// Song, Ray, Sokolov, Lefebvre, arXiv 1609.03032).
// The heights are ported from OrcaSlicer, src/libslic3r/ContourZ.cpp at db9ef4684b, AGPL-3.0, with the repairs of its pull requests
// 13452, 13508, 13510 and 13766:
// https://github.com/OrcaSlicer/OrcaSlicer/blob/db9ef4684b/src/libslic3r/ContourZ.cpp
// Different here: heights work on a raft too, every part of an object has its own mesh, the points between two corners are merged
// within a fixed tolerance, no line goes above the top of its layer, where later lines and ways of the layer would hit it,
// and no line goes into a line that is already there.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "../AABBMesh.hpp"
#include "../ExtrusionEntity.hpp"

namespace Slic3r {

// The parts of one object, in the coordinates of its slices. An AABBMesh points to its triangles, so both stay where they are.
class ModelSurface
{
public:
    struct Hit
    {
        double z     = 0.;
        double slope = 0.; // radians, 0 = flat
    };

    // `negative`: the parts that are cut out of the others
    explicit ModelSurface(std::vector<indexed_triangle_set> parts, std::vector<indexed_triangle_set> negative = {})
        : m_parts(std::move(parts)), m_negative(std::move(negative))
    {
        m_meshes.reserve(m_parts.size());
        for (const indexed_triangle_set& part : m_parts)
            m_meshes.emplace_back(part);
        m_negative_meshes.reserve(m_negative.size());
        for (const indexed_triangle_set& part : m_negative)
            m_negative_meshes.emplace_back(part);
    }
    ModelSurface(const ModelSurface&)            = delete;
    ModelSurface& operator=(const ModelSurface&) = delete;

    // The first place straight above (x, y, z) where the object ends. Nothing if that point is outside.
    std::optional<Hit> top_above(double x, double y, double z) const
    {
        std::optional<Hit> top;
        // Where parts overlap or stand on each other, the surface of one can be inside the next.
        for (size_t round = 0; round < m_meshes.size(); ++round) {
            const double start = top ? top->z + 0.001 : z; // inside a part that begins right here
            bool         higher = false;
            for (const AABBMesh& mesh : m_meshes) {
                const AABBMesh::hit_result hit = mesh.query_ray_hit(Vec3d(x, y, start), Vec3d(0., 0., 1.));
                if (!hit.is_hit() || hit.normal().z() <= 0.)
                    continue;
                if (const double hit_z = start + hit.distance(); !top || hit_z > top->z + EPSILON) {
                    top    = Hit{hit_z, std::acos(std::min(1., hit.normal().z()))};
                    higher = true;
                }
            }
            if (!higher)
                break;
        }
        if (!top)
            return top;
        // The floor of a pocket or engraving: the object ends where a negative part begins. Its underside is that floor.
        const double start = z - EPSILON; // the slice can lie exactly in the floor
        for (const AABBMesh& mesh : m_negative_meshes) {
            const AABBMesh::hit_result hit = mesh.query_ray_hit(Vec3d(x, y, start), Vec3d(0., 0., 1.));
            if (!hit.is_hit())
                continue;
            if (hit.normal().z() > 0.)
                return {}; // the point is inside the negative part
            if (const double hit_z = start + hit.distance(); hit.normal().z() < 0. && hit_z < top->z)
                top = Hit{hit_z, std::acos(std::min(1., -hit.normal().z()))};
        }
        return top;
    }

private:
    std::vector<indexed_triangle_set> m_parts, m_negative;
    std::vector<AABBMesh>             m_meshes, m_negative_meshes;
};

// Heights of the lines that one layer of one object has got so far, on a grid. No later line of the layer may go below them.
class PrintedHeights
{
public:
    // Counts from the next settle() on: a line does not stand in its own way.
    void add(const Vec2d& point, double height, double radius) { m_fresh.push_back({point, height, radius}); }
    // True if there was anything new.
    bool settle()
    {
        if (m_fresh.empty())
            return false;
        for (const Dot& dot : m_fresh)
            for_each_cell(dot.point, dot.radius, [this, &dot](uint64_t cell) {
                if (const auto [it, added] = m_cells.try_emplace(cell, float(dot.height)); !added)
                    it->second = std::max(it->second, float(dot.height));
            });
        m_fresh.clear();
        return true;
    }
    // The highest line within `radius` of the middle of the nozzle, `none` if nothing is there.
    double at(const Vec2d& point, double none, double radius = 0.1) const
    {
        double highest = none;
        if (!m_cells.empty())
            for_each_cell(point, radius, [this, &highest](uint64_t cell) {
                if (const auto it = m_cells.find(cell); it != m_cells.end())
                    highest = std::max(highest, double(it->second));
            });
        return highest;
    }

private:
    static constexpr double CELL = 0.1; // mm
    template<class Fn> static void for_each_cell(const Vec2d& point, double radius, Fn&& fn)
    {
        const auto first = [radius](double v) { return int(std::floor((v - radius) / CELL)); };
        const auto last  = [radius](double v) { return int(std::floor((v + radius) / CELL)); };
        for (int y = first(point.y()); y <= last(point.y()); ++y)
            for (int x = first(point.x()); x <= last(point.x()); ++x)
                if ((Vec2d((x + 0.5) * CELL, (y + 0.5) * CELL) - point).squaredNorm() <= radius * radius)
                    fn((uint64_t(uint32_t(x)) << 32) | uint32_t(y));
    }

    struct Dot { Vec2d point; double height, radius; };
    std::vector<Dot>                    m_fresh;
    std::unordered_map<uint64_t, float> m_cells;
};

struct SurfaceContourLimits
{
    double height     = 0.; // of the layer
    double min_z      = 0.; // zaa_min_z
    double wall_angle = 0.; // zaa_minimize_perimeter_height, degrees
};

inline bool is_contoured_role(ExtrusionRole role)
{
    return role == erTopSolidInfill || role == erIroning || role == erExternalPerimeter || role == erPerimeter ||
           role == erGapFill;
}

// How far the nozzle goes down from the top of the layer: 0 or negative. `surface_z`: height of the surface above that top.
inline double surface_contour_offset(const SurfaceContourLimits& limits, ExtrusionRole role, double line_width, double surface_z, double slope)
{
    const bool   wall     = role == erPerimeter || role == erExternalPerimeter;
    const double min_down = -(limits.height - limits.min_z);
    double       d        = surface_z;
    // The outer edge of the line would stand out of a steep slope.
    if (wall && d > min_down && limits.wall_angle > 0. && limits.wall_angle < slope * 180. / M_PI)
        d = std::max(min_down, d - 0.5 * line_width * std::sin(slope));
    return d < -limits.height ? 0. : std::clamp(d, min_down, 0.); // too far below, this is not the top surface
}

// Heights at equal distances along a segment -> as few straight stretches as possible, none of them off by more than `tolerance`.
// `out`: the ends of the stretches as (index, height). The first and the last height stay exact.
inline void merge_contour_heights(const std::vector<double>& heights, double tolerance, std::vector<std::pair<size_t, double>>& out)
{
    out.clear();
    if (heights.size() < 2)
        return;
    size_t from = 0;
    double low = -std::numeric_limits<double>::max(), high = std::numeric_limits<double>::max(); // slopes that pass all heights so far
    for (size_t i = 1; i < heights.size(); ++i) {
        double steps = double(i - from), slope = (heights[i] - heights[from]) / steps;
        if (slope < low || slope > high) {
            from = i - 1;
            out.emplace_back(from, heights[from]);
            low   = -std::numeric_limits<double>::max();
            high  = std::numeric_limits<double>::max();
            steps = 1.;
        }
        low  = std::max(low, (heights[i] - tolerance - heights[from]) / steps);
        high = std::min(high, (heights[i] + tolerance - heights[from]) / steps);
    }
    out.emplace_back(heights.size() - 1, heights.back());
}

} // namespace Slic3r

#endif // slic3r_GCode_SurfaceContour_hpp_
