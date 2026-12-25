#include "GradientPreview.hpp"

#include <GL/glew.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <unordered_map>

#include "3DScene.hpp"
#include "GLShader.hpp"
#include "GUI_App.hpp"
#include "libslic3r/GradientField.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/MixedGradient.hpp"
#include "libslic3r/filament_mixer.h"

namespace Slic3r {
namespace GUI {

std::vector<GradientPreview::Slot> GradientPreview::build_slots(const std::vector<ColorRGBA>& extruder_colors)
{
    std::vector<Slot> slots;
    const PresetBundle* pb = wxGetApp().preset_bundle;
    if (pb == nullptr || extruder_colors.empty())
        return slots;
    const auto& rows = pb->mixed_filaments.mixed_filaments();
    if (rows.empty())
        return slots;

    const size_t num_physical = static_cast<size_t>(std::max(wxGetApp().filaments_cnt(), 0));
    if (num_physical == 0 || extruder_colors.size() <= num_physical)
        return slots;

    for (unsigned int state = static_cast<unsigned int>(num_physical) + 1; state <= extruder_colors.size() && slots.size() < size_t(MAX_SLOTS); ++state) {
        const MixedFilament* mf = pb->mixed_filaments.mixed_filament_from_id(state, num_physical);
        if (mf == nullptr || !mf->enabled)
            continue;
        const MixedGradient::GradientCourse course = gradient_course(*mf, num_physical);
        if (!course.valid() || std::any_of(course.stops.begin(), course.stops.end(), [num_physical](unsigned int id) { return id == 0 || id > num_physical; }))
            continue;

        Slot slot;
        slot.state  = state;
        slot.course = course;
        slot.bottom_up = mf->gradient_bottom_up;
        for (int p = 0; p < LUT_POINTS; ++p) {
            // The colour the eye sees at this height. How well the layers can really mix it plays no role: what two passes
            // cannot do is spread over several layers.
            const MixedGradient::Sample sample = MixedGradient::sample(course, double(p) / double(LUT_POINTS - 1) * double(course.segments()));
            const ColorRGBA& col_a = extruder_colors[sample.first - 1];
            const ColorRGBA& col_b = extruder_colors[sample.second - 1];
            unsigned char r = col_a.r_uchar(), g = col_a.g_uchar(), b = col_a.b_uchar();
            if (sample.first != sample.second) // pure colours are shown exactly, without the mixing model
                filament_mixer_lerp_anchored(col_a.r_uchar(), col_a.g_uchar(), col_a.b_uchar(), col_b.r_uchar(), col_b.g_uchar(), col_b.b_uchar(),
                                             float(sample.share_second), &r, &g, &b);
            // The same adjustment every painted colour gets (keeps black readable).
            const ColorRGBA shown = adjust_color_for_rendering(ColorRGBA(float(r) / 255.f, float(g) / 255.f, float(b) / 255.f, 1.f));
            slot.lut[size_t(p) * 3 + 0] = shown.r();
            slot.lut[size_t(p) * 3 + 1] = shown.g();
            slot.lut[size_t(p) * 3 + 2] = shown.b();
        }
        slots.emplace_back(std::move(slot));
    }
    return slots;
}

GradientLock GradientPreview::lock_rule(unsigned int filament)
{
    const PresetBundle*  bundle       = wxGetApp().preset_bundle;
    const size_t         num_physical = static_cast<size_t>(std::max(wxGetApp().filaments_cnt(), 0));
    const MixedFilament* mixed        = bundle == nullptr ? nullptr : bundle->mixed_filaments.mixed_filament_from_id(filament, num_physical);
    if (mixed == nullptr || gradient_stop_ids(*mixed, num_physical).empty())
        return GradientLock::Keep;
    return mixed->gradient_bottom_up ? GradientLock::Release : GradientLock::Lock;
}

int GradientPreview::slot_of_state(const std::vector<Slot>& slots, unsigned int state)
{
    for (size_t i = 0; i < slots.size(); ++i)
        if (slots[i].state == state)
            return int(i) + 1;
    return 0;
}

namespace {

// What the parts print in each gradient (mesh coordinates), see gradient_pieces(). It changes with the paint, the mesh and
// the filament of the part, not with the transformation, so the paint is not read again while the user drags an object.
struct VolumePieces
{
    std::vector<uint64_t>       signature;
    std::vector<GradientPieces> pieces; // one entry per slot
};

struct ObjectRamps
{
    std::vector<uint64_t>              signature;
    std::vector<GradientPreview::Ramp> ramps;
};

std::unordered_map<const ModelVolume*, VolumePieces>      s_volume_cache;
std::map<std::pair<const ModelObject*, int>, ObjectRamps> s_object_cache;

void push_double(std::vector<uint64_t>& sig, double v)
{
    uint64_t bits = 0;
    static_assert(sizeof(bits) == sizeof(v), "unexpected double size");
    std::memcpy(&bits, &v, sizeof(bits));
    sig.push_back(bits);
}

void push_matrix(std::vector<uint64_t>& sig, const Transform3d& m)
{
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            push_double(sig, m.matrix()(r, c));
}

// The filament a part prints in where it is not painted.
unsigned int part_filament(const ModelVolume& volume)
{
    return static_cast<unsigned int>(std::max(volume.extruder_id(), 1));
}

const std::vector<GradientPieces>& volume_pieces(const ModelVolume& volume, const std::vector<GradientPreview::Slot>& slots)
{
    std::vector<unsigned int> filaments;
    std::vector<uint64_t>     signature{static_cast<uint64_t>(volume.mmu_segmentation_facets.timestamp()),
                                    reinterpret_cast<uintptr_t>(volume.mesh_ptr().get()), part_filament(volume)};
    for (const GradientPreview::Slot& s : slots) {
        filaments.push_back(s.state);
        signature.push_back(s.state);
    }
    VolumePieces& cached = s_volume_cache[&volume];
    if (cached.signature != signature) {
        cached.pieces.clear();
        for (const unsigned int filament : filaments)
            cached.pieces.emplace_back(gradient_pieces(volume, filament));
        cached.signature = std::move(signature);
    }
    return cached.pieces;
}

// `direction` is a unit vector in the frame of the bed.
void add_points(GradientPreview::Range& range, const std::vector<Vec3f>& vertices, const Transform3d& to_bed, const Vec3d& direction)
{
    const Vec3d  along  = to_bed.linear().transpose() * direction;
    const double offset = direction.dot(to_bed.translation());
    for (const Vec3f& v : vertices)
        range.add(along.x() * v.x() + along.y() * v.y() + along.z() * v.z() + offset);
}

} // namespace

std::vector<GradientPreview::Ramp> GradientPreview::object_ramps(const ModelObject& object, int instance_idx, const Transform3d& bed_matrix,
                                                                 const std::vector<Slot>& slots)
{
    std::vector<Ramp> out(slots.size());
    if (slots.empty() || instance_idx < 0 || size_t(instance_idx) >= object.instances.size())
        return out;

    // What is below the bed is not printed. While an object is being dragged it may dip into the bed for a moment, though.
    const bool at_rest = bed_matrix.isApprox(object.instances[size_t(instance_idx)]->get_transformation().get_matrix());

    // Cheap fingerprint of everything the result depends on.
    std::vector<uint64_t> signature;
    signature.reserve(32 + object.volumes.size() * 20);
    push_matrix(signature, bed_matrix);
    signature.push_back(at_rest ? 1 : 0);
    for (const Slot& s : slots) {
        signature.push_back(s.state);
        push_double(signature, s.course.repeating ? s.course.length_mm : 0.);
        signature.push_back(s.bottom_up ? 1 : 0);
    }
    for (const ModelVolume* mv : object.volumes) {
        if (!mv->is_model_part())
            continue;
        signature.push_back(reinterpret_cast<uintptr_t>(mv));
        signature.push_back(reinterpret_cast<uintptr_t>(mv->mesh_ptr().get()));
        signature.push_back(static_cast<uint64_t>(mv->mmu_segmentation_facets.timestamp()));
        signature.push_back(part_filament(*mv));
        push_matrix(signature, mv->get_matrix());
    }

    const auto key = std::make_pair(&object, instance_idx);
    if (auto it = s_object_cache.find(key); it != s_object_cache.end() && it->second.signature == signature && it->second.ramps.size() == slots.size())
        return it->second.ramps;

    if (s_volume_cache.size() > 256)
        s_volume_cache.clear();
    if (s_object_cache.size() > 64)
        s_object_cache.clear();

    // As in the slicer: the direction each gradient is locked to, else straight up.
    std::vector<Vec3d> directions(slots.size(), Vec3d::UnitZ());
    for (size_t i = 0; i < slots.size(); ++i)
        if (!slots[i].bottom_up)
            directions[i] = gradient_direction(object, bed_matrix, slots[i].state).value_or(directions[i]);

    // What each filament covers along its gradient, painted or assigned, and what the whole object does.
    std::vector<Range>                       ranges(slots.size()), whole(slots.size());
    static const GradientPieces              nothing;
    std::vector<std::vector<const GradientPieces*>> pieces(slots.size(), std::vector<const GradientPieces*>(object.volumes.size(), &nothing)); // in s_volume_cache
    std::vector<Transform3d>                 trafos;
    for (size_t volume_idx = 0; volume_idx < object.volumes.size(); ++volume_idx) {
        const ModelVolume* mv     = object.volumes[volume_idx];
        const Transform3d  to_bed = bed_matrix * mv->get_matrix();
        trafos.emplace_back(to_bed);
        if (!mv->is_model_part())
            continue;
        const bool        has_hull = mv->get_convex_hull_shared_ptr() != nullptr && !mv->get_convex_hull().empty();
        const std::vector<Vec3f>& outline = has_hull ? mv->get_convex_hull().its.vertices : mv->mesh().its.vertices;
        const std::vector<GradientPieces>& volume = volume_pieces(*mv, slots);
        for (size_t i = 0; i < slots.size(); ++i)
            pieces[i][volume_idx] = &volume[i];
        for (size_t i = 0; i < slots.size(); ++i)
            add_points(whole[i], outline, to_bed, directions[i]);
    }

    int next_line = 1;
    for (size_t i = 0; i < slots.size(); ++i) {
        const std::vector<GradientLine> lines = gradient_lines(pieces[i], trafos, directions[i]);
        for (const GradientLine& line : lines) {
            if (line.direction)
                continue; // counts along another direction
            ranges[i].add(line.lo);
            ranges[i].add(line.hi);
        }
        // Nothing to go by yet, e.g. during the very first stroke: the whole object.
        Range range = ranges[i].valid() ? ranges[i] : whole[i];
        if (!range.valid())
            range = Range{0., 1.};
        out[i].upright = std::hypot(directions[i].x(), directions[i].y()) < 0.01 && directions[i].z() > 0.;
        const bool from_bed = at_rest && std::hypot(directions[i].x(), directions[i].y()) < 1e-4 && directions[i].z() > 0.;
        if (from_bed && range.hi > 0.)
            range.lo = std::max(range.lo, 0.);
        MixedGradient::GradientCourse course = slots[i].course;
        course.set_range(range.lo, range.hi);
        const auto plane_of = [&bed_matrix](const Vec3d& direction, const MixedGradient::GradientCourse& course) -> Vec4d {
            const double scale = 1. / course.length_mm;
            return bed_matrix.matrix().transpose() * Vec4d(direction.x() * scale, direction.y() * scale, direction.z() * scale, -scale * course.origin_mm);
        };
        out[i].plane = plane_of(directions[i], course);

        if (lines.empty() || (lines.size() == 1 && !lines.front().direction) || next_line + int(lines.size()) > MAX_LINES)
            continue;
        out[i].first_line = next_line;
        next_line += int(lines.size());
        out[i].line_of_piece.resize(object.volumes.size());
        out[i].assigned.resize(object.volumes.size());
        for (size_t volume_idx = 0; volume_idx < object.volumes.size(); ++volume_idx) {
            out[i].line_of_piece[volume_idx].assign(pieces[i][volume_idx]->pieces.size(), 0);
            out[i].assigned[volume_idx] = pieces[i][volume_idx]->assigned;
        }
        for (size_t k = 0; k < lines.size(); ++k) {
            MixedGradient::GradientCourse line = slots[i].course;
            line.set_range(from_bed && !lines[k].direction && lines[k].hi > 0. ? std::max(lines[k].lo, 0.) : lines[k].lo, lines[k].hi);
            out[i].lines.push_back(plane_of(lines[k].direction.value_or(directions[i]), line));
            for (const auto& [volume_idx, piece] : lines[k].pieces)
                out[i].line_of_piece[volume_idx][piece] = int(k);
        }
    }

    s_object_cache[key] = ObjectRamps{std::move(signature), out};
    return out;
}

void GradientPreview::upload(GLShaderProgram& shader, const std::vector<Slot>& slots, bool markers)
{
    std::array<float, MAX_SLOTS * LUT_POINTS * 3> lut{};
    for (size_t i = 0; i < slots.size() && i < size_t(MAX_SLOTS); ++i)
        std::copy(slots[i].lut.begin(), slots[i].lut.end(), lut.begin() + i * LUT_POINTS * 3);
    const int lut_loc = shader.get_uniform_location("gradient_lut");
    if (lut_loc >= 0)
        glsafe(::glUniform3fv(lut_loc, GLsizei(lut.size() / 3), lut.data()));
    std::array<float, MAX_SLOTS> repeats{};
    for (size_t i = 0; i < slots.size() && i < size_t(MAX_SLOTS); ++i)
        repeats[i] = slots[i].course.repeating ? 1.f : 0.f;
    const int repeats_loc = shader.get_uniform_location("gradient_repeats");
    if (repeats_loc >= 0)
        glsafe(::glUniform1fv(repeats_loc, GLsizei(repeats.size()), repeats.data()));
    shader.set_uniform("gradient_markers", markers);
}

void GradientPreview::set_ramps(GLShaderProgram& shader, const std::vector<Ramp>& ramps, const Transform3d& object_from_world)
{
    std::array<float, MAX_SLOTS * 4> planes{};
    for (size_t i = 0; i < ramps.size() && i < size_t(MAX_SLOTS); ++i) {
        const Vec4d plane = object_from_world.matrix().transpose() * ramps[i].plane;
        for (int k = 0; k < 4; ++k)
            planes[i * 4 + size_t(k)] = float(plane(k));
    }
    const int plane_loc = shader.get_uniform_location("gradient_plane");
    if (plane_loc >= 0)
        glsafe(::glUniform4fv(plane_loc, GLsizei(MAX_SLOTS), planes.data()));

    std::array<float, MAX_LINES * 4> lines{};
    for (const Ramp& ramp : ramps)
        for (size_t k = 0; k < ramp.lines.size() && size_t(ramp.first_line) + k < size_t(MAX_LINES); ++k) {
            const Vec4d plane = object_from_world.matrix().transpose() * ramp.lines[k];
            for (int c = 0; c < 4; ++c)
                lines[(size_t(ramp.first_line) + k) * 4 + size_t(c)] = float(plane(c));
        }
    const int lines_loc = shader.get_uniform_location("gradient_lines");
    if (lines_loc >= 0)
        glsafe(::glUniform4fv(lines_loc, GLsizei(MAX_LINES), lines.data()));
}

const std::vector<indexed_triangle_set>& GradientPreview::pieces(const ModelVolume& volume, const std::vector<Slot>& slots, size_t slot)
{
    return volume_pieces(volume, slots)[slot].pieces;
}

void GradientPreview::select_slot(GLShaderProgram& shader, int slot, int line)
{
    shader.set_uniform("gradient_line", line);
    shader.set_uniform("gradient_slot", slot);
}

void GradientPreview::reset(GLShaderProgram& shader)
{
    shader.set_uniform("gradient_slot", 0);
    shader.set_uniform("gradient_line", 0);
    shader.set_uniform("gradient_markers", false);
}

} // namespace GUI
} // namespace Slic3r
