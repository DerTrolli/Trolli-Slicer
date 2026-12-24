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
        for (int p = 0; p < LUT_POINTS; ++p) {
            // The colour the eye sees at this height. How well the layers can really mix it plays no role: what two passes
            // cannot do is spread over several layers.
            const MixedGradient::Sample sample = MixedGradient::sample(course, double(p) / double(LUT_POINTS - 1) * double(course.segments()));
            const ColorRGBA& col_a = extruder_colors[sample.first - 1];
            const ColorRGBA& col_b = extruder_colors[sample.second - 1];
            unsigned char r = col_a.r_uchar(), g = col_a.g_uchar(), b = col_a.b_uchar();
            if (sample.first != sample.second) // pure colours are shown exactly, without the mixing model
                filament_mixer_lerp(col_a.r_uchar(), col_a.g_uchar(), col_a.b_uchar(), col_b.r_uchar(), col_b.g_uchar(), col_b.b_uchar(),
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

int GradientPreview::slot_of_state(const std::vector<Slot>& slots, unsigned int state)
{
    for (size_t i = 0; i < slots.size(); ++i)
        if (slots[i].state == state)
            return int(i) + 1;
    return 0;
}

namespace {

// What the parts print in each gradient (mesh coordinates), see gradient_points(). It changes with the paint, the mesh and
// the filament of the part, not with the transformation, so the paint is not read again while the user drags an object.
struct VolumePoints
{
    std::vector<uint64_t>           signature;
    std::vector<std::vector<Vec3f>> points; // one list per slot
};

struct ObjectRamps
{
    std::vector<uint64_t>              signature;
    std::vector<GradientPreview::Ramp> ramps;
};

std::unordered_map<const ModelVolume*, VolumePoints>      s_volume_cache;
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

const std::vector<std::vector<Vec3f>>& volume_points(const ModelVolume& volume, const std::vector<GradientPreview::Slot>& slots)
{
    std::vector<unsigned int> filaments;
    std::vector<uint64_t>     signature{static_cast<uint64_t>(volume.mmu_segmentation_facets.timestamp()),
                                    reinterpret_cast<uintptr_t>(volume.mesh_ptr().get()), part_filament(volume)};
    for (const GradientPreview::Slot& s : slots) {
        filaments.push_back(s.state);
        signature.push_back(s.state);
    }
    VolumePoints& cached = s_volume_cache[&volume];
    if (cached.signature != signature) {
        cached.points    = gradient_points(volume, filaments);
        cached.signature = std::move(signature);
    }
    return cached.points;
}

void add_heights(GradientPreview::Range& range, const std::vector<Vec3f>& vertices, const Transform3d& to_bed)
{
    const double m20 = to_bed.matrix()(2, 0), m21 = to_bed.matrix()(2, 1), m22 = to_bed.matrix()(2, 2), m23 = to_bed.matrix()(2, 3);
    for (const Vec3f& v : vertices)
        range.add(m20 * v.x() + m21 * v.y() + m22 * v.z() + m23);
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

    // Heights each filament covers, painted or assigned, and the height of the whole object.
    std::vector<Range> ranges(slots.size());
    Range              whole;
    for (const ModelVolume* mv : object.volumes) {
        if (!mv->is_model_part())
            continue;
        const Transform3d to_bed = bed_matrix * mv->get_matrix();
        const bool        has_hull = mv->get_convex_hull_shared_ptr() != nullptr && !mv->get_convex_hull().empty();
        const std::vector<Vec3f>& outline = has_hull ? mv->get_convex_hull().its.vertices : mv->mesh().its.vertices;
        add_heights(whole, outline, to_bed);

        const std::vector<std::vector<Vec3f>>& points = volume_points(*mv, slots);
        for (size_t i = 0; i < slots.size(); ++i)
            add_heights(ranges[i], points[i], to_bed);
    }

    for (size_t i = 0; i < slots.size(); ++i) {
        // Nothing to go by yet, e.g. during the very first stroke: the height of the object.
        Range range = ranges[i].valid() ? ranges[i] : whole;
        if (!range.valid())
            range = Range{0., 1.};
        if (at_rest && range.hi > 0.)
            range.lo = std::max(range.lo, 0.);
        MixedGradient::GradientCourse course = slots[i].course;
        course.set_range(range.lo, range.hi);
        const double scale = 1. / course.length_mm;
        out[i].plane = bed_matrix.matrix().transpose() * Vec4d(0., 0., scale, -scale * course.origin_mm);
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
}

void GradientPreview::select_slot(GLShaderProgram& shader, int slot)
{
    shader.set_uniform("gradient_slot", slot);
}

void GradientPreview::reset(GLShaderProgram& shader)
{
    shader.set_uniform("gradient_slot", 0);
    shader.set_uniform("gradient_markers", false);
}

} // namespace GUI
} // namespace Slic3r
