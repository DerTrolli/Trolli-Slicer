// Sharp edges of a displaced mesh.
//
// Trolli Slicer: ported from BumpMesh (stlTexturizer), js/displacement.js, _findCreases to _guardReleasedFolds.
// Copyright (c) 2026 CNCKitchen (Stefan Hermann) and contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// Moving every point along one averaged normal rounds hard edges off: a point on a 90 degree edge travels at 45 degrees and ends
// up only 0.71 times the height from each face, a groove along the edge. Here such a point is sampled once for each face that
// meets there and moved to where the displaced faces meet. It is still one vector per position, so the mesh stays closed.

#include <cstdint>
#include <vector>

#include "libslic3r/Point.hpp"
#include "TextureBakeIndex.hpp"

namespace Slic3r {
namespace TextureBake {

class Creases
{
public:
    // Positions where the corner normals of `geometry` fall into several groups. `vertex_id` is the position of every corner.
    void find(const TriSoup &geometry, const std::vector<int> &vertex_id, size_t unique_count);
    // Adds a triangle to the groups at its corners, `t` is its first corner.
    void add_triangle(const TriSoup &geometry, const std::vector<int> &vertex_id, size_t t, double face_area, bool masked, bool excluded);
    // Keeps only the edges that are sharp (50 degrees), the others are handled like a round surface.
    void finish();

    bool empty() const { return m_active == 0; }
    // -1 for a position that is not on a sharp edge
    int  slot(int position) const { return m_slot_of.empty() ? -1 : m_slot_of[size_t(position)]; }

    // For smoothing over the surface without crossing a sharp edge there is one node per position and group.
    size_t node_count() const { return m_unique_count + m_extra_nodes; }
    int    node(const std::vector<int> &vertex_id, size_t corner) const;
    int    group_node(int slot, int group) const;

    struct Group
    {
        Vec3d   normal   = Vec3d::Zero();
        Vec3d   inward   = Vec3d::Zero(); // into the face, away from the edge
        double  area     = 0.;
        double  masked   = 0.;            // area of its faces that the angle limits leave alone
        double  height   = 0.;            // set by the caller, in millimeters
        bool    excluded = false;         // has a face without texture: stays at height 0
    };
    size_t       slot_count() const { return m_position.size(); }
    bool         active(size_t slot) const { return m_is_active[slot] != 0; }
    int          position(size_t slot) const { return m_position[slot]; }
    int          group_count(size_t slot) const { return m_start[slot + 1] - m_start[slot]; }
    Group       &group(size_t slot, int g) { return m_groups[size_t(m_start[slot] + g)]; }
    const Group &group(size_t slot, int g) const { return m_groups[size_t(m_start[slot] + g)]; }
    // The edge between a face with texture and one without: it moves, although the second face stays flat.
    void         release(size_t slot) { m_released[slot] = 1; }

    // Where every sharp position moves to, by slot. `normals` and `heights` are those of the smooth surface, by position.
    std::vector<Vec3d> moves(const TriSoup &geometry, const std::vector<int> &vertex_id, const std::vector<Vec3d> &normals,
                             const std::vector<double> &heights) const;

private:
    void guard_released_folds(std::vector<Vec3d> &moves, const TriSoup &geometry, const std::vector<int> &vertex_id,
                              const std::vector<Vec3d> &normals, const std::vector<double> &heights) const;

    size_t               m_unique_count = 0, m_extra_nodes = 0, m_active = 0;
    std::vector<int>     m_slot_of, m_position, m_start, m_extra_start;
    std::vector<uint8_t> m_group_of; // by corner
    std::vector<uint8_t> m_is_active, m_released;
    std::vector<Group>   m_groups;
};

} // namespace TextureBake
} // namespace Slic3r
