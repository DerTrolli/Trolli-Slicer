// Trolli Slicer: ported from BumpMesh (stlTexturizer), js/displacement.js, _findCreases to _guardReleasedFolds.
// Copyright (c) 2026 CNCKitchen (Stefan Hermann) and contributors
// SPDX-License-Identifier: AGPL-3.0-only
#include "TextureBakeCrease.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Slic3r {
namespace TextureBake {

// Corner normals within this angle belong to the same smooth group (subdivision splits groups at 30 degrees).
static const double CREASE_GROUP_COS = std::cos(20. * M_PI / 180.);
// Gentler breaks (coarse cylinders, chamfers) stay on the smooth path: the groove is small there, 3 % at 30 and 10 % at 50 degrees.
static const double SHARP_CREASE_COS = std::cos(50. * M_PI / 180.);
static constexpr int MAX_GROUPS = 6;
// On acute wedges the exact meeting point runs away, so the move is capped at this multiple of the largest height.
static constexpr double MITER_LIMIT = 2.;
// Pull towards the move along the averaged normal. Only decides the directions that the faces leave free.
static constexpr double MITER_RIDGE = 0.01;
// How much of the way to the next point of a face an edge may move into that face; half of it when that point is on an edge, too.
static constexpr double INTRUSION_SHARE = 0.9;
static constexpr int    FOLD_GUARD_ROUNDS  = 6;
static constexpr double FOLD_GUARD_MIN_COS = 0.05; // a triangle tilted by more than 87 degrees counts as folded

void Creases::find(const TriSoup &geometry, const std::vector<int> &vertex_id, size_t unique_count)
{
    *this          = Creases();
    m_unique_count = unique_count;

    const size_t         count = vertex_id.size();
    std::vector<int>     first(unique_count, -1);
    std::vector<uint8_t> candidate(unique_count, 0);
    bool                 any = false;
    for (size_t i = 0; i < count; ++i) {
        const size_t id = size_t(vertex_id[i]);
        if (first[id] < 0)
            first[id] = int(i);
        else if (!candidate[id] && double(geometry.nrm[i].dot(geometry.nrm[size_t(first[id])])) < CREASE_GROUP_COS)
            candidate[id] = any = true;
    }
    if (!any)
        return;

    m_slot_of.assign(unique_count, -1);
    for (size_t id = 0; id < unique_count; ++id)
        if (candidate[id]) {
            m_slot_of[id] = int(m_position.size());
            m_position.push_back(int(id));
        }

    const size_t       slots = m_position.size();
    std::vector<int>   groups(slots, 0);
    std::vector<Vec3f> representative(slots * MAX_GROUPS);
    m_group_of.assign(count, 0);
    for (size_t i = 0; i < count; ++i) {
        const int s = m_slot_of[size_t(vertex_id[i])];
        if (s < 0)
            continue;
        const Vec3f &n        = geometry.nrm[i];
        int          best     = -1;
        double       best_dot = -2.;
        for (int g = 0; g < groups[size_t(s)]; ++g)
            if (const double dot = double(n.dot(representative[size_t(s) * MAX_GROUPS + size_t(g)])); dot > best_dot) {
                best_dot = dot;
                best     = g;
            }
        // Past MAX_GROUPS the corner joins its closest group.
        if ((best < 0 || best_dot < CREASE_GROUP_COS) && groups[size_t(s)] < MAX_GROUPS) {
            best = groups[size_t(s)]++;
            representative[size_t(s) * MAX_GROUPS + size_t(best)] = n;
        }
        m_group_of[i] = uint8_t(std::max(best, 0));
    }

    m_start.assign(slots + 1, 0);
    for (size_t s = 0; s < slots; ++s)
        m_start[s + 1] = m_start[s] + groups[s];
    m_groups.assign(size_t(m_start.back()), Group());
    m_released.assign(slots, 0);
    m_is_active.assign(slots, 0);
    m_extra_start.assign(slots, 0);
}

void Creases::add_triangle(const TriSoup &geometry, const std::vector<int> &vertex_id, size_t t, double face_area, bool masked, bool excluded)
{
    if (m_slot_of.empty())
        return;
    const Vec3d center = (geometry.pos[t].cast<double>() + geometry.pos[t + 1].cast<double>() + geometry.pos[t + 2].cast<double>()) / 3.;
    for (size_t i = t; i < t + 3; ++i) {
        const int s = m_slot_of[size_t(vertex_id[i])];
        if (s < 0)
            continue;
        Group &to = this->group(size_t(s), m_group_of[i]);
        to.normal += geometry.nrm[i].cast<double>() * face_area;
        to.inward += center - geometry.pos[i].cast<double>();
        to.area += face_area;
        if (masked)
            to.masked += face_area;
        to.excluded |= excluded;
    }
}

void Creases::finish()
{
    for (size_t s = 0; s < this->slot_count(); ++s) {
        const int n     = this->group_count(s);
        int       valid = 0;
        for (int g = 0; g < n; ++g) {
            Group       &group  = this->group(s, g);
            const double length = group.normal.norm();
            if (length > 0. && group.area > 0.) {
                group.normal /= length;
                ++valid;
            } else {
                // only degenerate faces: no plane to honour
                group.area   = 0.;
                group.normal = Vec3d::Zero();
            }
        }
        double min_dot = 1.;
        int    a_valid = -1, b_valid = -1;
        for (int a = 0; a < n; ++a) {
            if (!(this->group(s, a).area > 0.))
                continue;
            (a_valid < 0 ? a_valid : b_valid) = a;
            for (int b = a + 1; b < n; ++b)
                if (this->group(s, b).area > 0.)
                    min_dot = std::min(min_dot, this->group(s, a).normal.dot(this->group(s, b).normal));
        }
        if (valid < 2 || min_dot > SHARP_CREASE_COS) {
            m_slot_of[size_t(m_position[s])] = -1;
            continue;
        }
        m_is_active[s]   = 1;
        m_extra_start[s] = int(m_extra_nodes);
        m_extra_nodes += size_t(n - 1);
        ++m_active;

        // With exactly two faces the position is on one line: "into the face" is measured straight across it, as the average
        // direction of the centres leans along the line with the triangulation.
        Vec3d line = Vec3d::Zero();
        if (valid == 2) {
            line = this->group(s, a_valid).normal.cross(this->group(s, b_valid).normal);
            if (const double length = line.norm(); length > 1e-9)
                line /= length;
            else
                line = Vec3d::Zero();
        }
        for (int g = 0; g < n; ++g) {
            Group &group = this->group(s, g);
            Vec3d  in    = group.inward;
            in -= in.dot(group.normal) * group.normal;
            in -= in.dot(line) * line;
            const double length = in.norm();
            group.inward        = group.area > 0. && length > 1e-12 ? Vec3d(in / length) : Vec3d(Vec3d::Zero());
        }
    }
}

int Creases::node(const std::vector<int> &vertex_id, size_t corner) const
{
    const int s = this->slot(vertex_id[corner]);
    return s < 0 ? vertex_id[corner] : this->group_node(s, m_group_of[corner]);
}

int Creases::group_node(int slot, int group) const
{
    return group == 0 ? m_position[size_t(slot)] : int(m_unique_count) + m_extra_start[size_t(slot)] + group - 1;
}

// Every face wants its displaced surface at its own height along its own normal: d * n = h for all of them. On a 90 degree edge that
// is d = h_a n_a + h_b n_b. Solved by least squares, as there are more faces at corners.
//
// Two guards, for when that point is away from the edge: it may not move far into a face it bounds, or it would pass the points of that
// face and fold it (inside corners, one face much higher than the other), and it may not run away on an acute wedge.
//
// Changed from BumpMesh, which allows no movement into a face at all. That leaves a ridge of the full depth along every edge when the
// texture goes inwards, and at a corner its projections, one after the other, end up outside of the model. Here an edge may go as far
// as the triangles next to it have room, for a texture that only goes inwards at least as far as without sharp edges.
std::vector<Vec3d> Creases::moves(const TriSoup &geometry, const std::vector<int> &vertex_id, const std::vector<Vec3d> &normals,
                                  const std::vector<double> &heights) const
{
    std::vector<Vec3d> out(this->slot_count(), Vec3d::Zero());

    // the room for every face at every edge point
    std::vector<double> room(m_groups.size(), std::numeric_limits<double>::max());
    for (size_t i = 0; i < vertex_id.size(); ++i) {
        const int s = this->slot(vertex_id[i]);
        if (s < 0)
            continue;
        const size_t t = i - i % 3;
        const size_t k = size_t(m_start[size_t(s)]) + m_group_of[i];
        for (size_t j = t; j < t + 3; ++j)
            if (j != i) {
                const Vec3d  to    = (geometry.pos[j] - geometry.pos[i]).cast<double>();
                const double depth = to.dot(m_groups[k].inward);
                if (depth > 1e-3 * to.norm())
                    room[k] = std::min(room[k], depth * (this->slot(vertex_id[j]) >= 0 ? 0.5 * INTRUSION_SHARE : INTRUSION_SHARE));
            }
    }

    for (size_t s = 0; s < this->slot_count(); ++s) {
        if (!m_is_active[s])
            continue;
        const int n     = this->group_count(s);
        double    h_sum = 0., area = 0., h_max = 0.;
        bool      only_inwards = true;
        for (int g = 0; g < n; ++g)
            if (const Group &group = this->group(s, g); group.area > 0.) {
                h_sum += group.area * group.height;
                area += group.area;
                h_max = std::max(h_max, std::abs(group.height));
                only_inwards &= group.height <= 0.;
            }
        if (h_max == 0.)
            continue;
        const Vec3d smooth = normals[size_t(m_position[s])] * (area > 0. ? h_sum / area : 0.);

        Eigen::Matrix3d m   = Eigen::Matrix3d::Identity() * MITER_RIDGE;
        Vec3d           rhs = smooth * MITER_RIDGE;
        for (int g = 0; g < n; ++g)
            if (const Group &group = this->group(s, g); group.area > 0.) {
                m += group.normal * group.normal.transpose();
                rhs += group.height * group.normal;
            }
        Vec3d move = std::abs(m.determinant()) > 1e-12 ? Vec3d(m.inverse() * rhs) : smooth;

        // The closest move that goes no further into any face than allowed (Dykstra's projections).
        double allowed[MAX_GROUPS], correction[MAX_GROUPS] = {};
        for (int g = 0; g < n; ++g) {
            allowed[g] = room[size_t(m_start[s] + g)];
            if (only_inwards)
                allowed[g] = std::max(allowed[g], smooth.dot(this->group(s, g).inward));
        }
        for (int round = 0; round < 30; ++round) {
            double change = 0.;
            for (int g = 0; g < n; ++g) {
                const Vec3d &in     = this->group(s, g).inward;
                const double before = correction[g];
                correction[g]       = in.isZero() ? 0. : std::max(0., move.dot(in) + before - allowed[g]);
                move += (before - correction[g]) * in;
                change = std::max(change, std::abs(before - correction[g]));
            }
            if (change < 1e-6)
                break;
        }
        if (const double length = move.norm(), limit = MITER_LIMIT * h_max; length > limit)
            move *= limit / length;
        out[s] = move;
    }
    if (std::any_of(m_released.begin(), m_released.end(), [](uint8_t r) { return r != 0; }))
        this->guard_released_folds(out, geometry, vertex_id, normals, heights);
    return out;
}

// Released edges move within the plane of the face without texture. Its triangles can have any shape, and a thin one turns over when
// the points of its edge move by different amounts. Every triangle that would is held back, in the end to 0.
void Creases::guard_released_folds(std::vector<Vec3d> &moves, const TriSoup &geometry, const std::vector<int> &vertex_id,
                                   const std::vector<Vec3d> &normals, const std::vector<double> &heights) const
{
    // Keep these faces exactly flat: the solution above has a little of its pull towards the averaged normal in it.
    for (size_t s = 0; s < this->slot_count(); ++s)
        if (m_is_active[s] && m_released[s])
            for (int round = 0; round < 3; ++round)
                for (int g = 0; g < this->group_count(s); ++g)
                    if (const Group &group = this->group(s, g); group.excluded && group.area > 0.)
                        moves[s] -= moves[s].dot(group.normal) * group.normal;

    const auto released = [this, &vertex_id](size_t corner) {
        const int s = this->slot(vertex_id[corner]);
        return s >= 0 && m_released[size_t(s)] ? s : -1;
    };
    std::vector<size_t> candidates;
    for (size_t t = 0; t + 2 < vertex_id.size(); t += 3)
        if (released(t) >= 0 || released(t + 1) >= 0 || released(t + 2) >= 0)
            candidates.push_back(t);

    std::vector<double> scale(this->slot_count(), 1.);
    for (int round = 0; round <= FOLD_GUARD_ROUNDS; ++round) {
        bool folded = false;
        for (const size_t t : candidates) {
            Vec3d before[3], after[3];
            for (size_t k = 0; k < 3; ++k) {
                const size_t id = size_t(vertex_id[t + k]);
                const int    s  = this->slot(int(id));
                before[k]       = geometry.pos[t + k].cast<double>();
                after[k]        = before[k] + (s >= 0 ? Vec3d(moves[size_t(s)] * scale[size_t(s)]) : Vec3d(normals[id] * heights[id]));
            }
            const Vec3d  n0 = (before[1] - before[0]).cross(before[2] - before[0]), n1 = (after[1] - after[0]).cross(after[2] - after[0]);
            const double l0 = n0.norm(), l1 = n1.norm();
            if (!(l0 > 1e-18) || (l1 > 1e-18 && n0.dot(n1) > FOLD_GUARD_MIN_COS * l0 * l1))
                continue;
            folded = true;
            for (size_t k = 0; k < 3; ++k)
                if (const int s = released(t + k); s >= 0)
                    scale[size_t(s)] = round < FOLD_GUARD_ROUNDS ? scale[size_t(s)] * 0.5 : 0.;
        }
        if (!folded)
            break;
    }
    for (size_t s = 0; s < moves.size(); ++s)
        moves[s] *= scale[s];
}

} // namespace TextureBake
} // namespace Slic3r
