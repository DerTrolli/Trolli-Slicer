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
#include "libslic3r/Model.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/filament_mixer.h"

namespace Slic3r {
namespace GUI {

namespace {

constexpr double EPS = 1e-6;

// Reads a float setting of the project (the mixed-filament layer limits live in the project config).
double project_float(const PresetBundle& pb, const char* key, double fallback)
{
    if (const ConfigOptionFloat* opt = pb.project_config.option<ConfigOptionFloat>(key))
        return opt->value;
    return fallback;
}

} // namespace

// Mirrors build_local_z_two_pass_heights() of the slicer (PrintObjectSlice.cpp): the share of filament A that fits into one layer
// is limited by the lower/upper sub-layer heights, so a gradient can be much less contrasty than the settings suggest.
double GradientPreview::effective_share_a(double start, double end, double t, double layer_height, double lower_bound, double upper_bound)
{
    if (layer_height <= EPS)
        return -1.;
    const double lo = std::max(0.01, lower_bound);
    const double hi = std::max(lo, upper_bound);
    if (layer_height < 2. * lo - EPS || layer_height > 2. * hi + EPS)
        return -1.; // the layer is not split, so the slicer prints no gradient
    const double h_a_min = std::max(lo, layer_height - hi);
    const double h_a_max = std::min(hi, layer_height - lo);
    if (h_a_min > h_a_max + EPS)
        return -1.;
    double share = start + (end - start) * std::clamp(t, 0., 1.);
    share        = std::clamp(share, 0.01, 0.99); // same limits as the slicer
    const double h_a = std::clamp(layer_height * share, h_a_min, h_a_max);
    return h_a / layer_height;
}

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

    // Layer-height settings that limit how far a layer can be split (read lazily: most projects have no gradient).
    bool   settings_read = false;
    double layer_height = 0.2, lower_bound = 0.04, upper_bound = 0.16;

    for (unsigned int state = static_cast<unsigned int>(num_physical) + 1; state <= extruder_colors.size() && slots.size() < size_t(MAX_SLOTS); ++state) {
        const MixedFilament* mf = pb->mixed_filaments.mixed_filament_from_id(state, num_physical);
        if (mf == nullptr || !mf->enabled || !is_simple_gradient(*mf))
            continue;
        if (mf->component_a == 0 || mf->component_b == 0 || mf->component_a == mf->component_b || mf->component_a > num_physical ||
            mf->component_b > num_physical)
            continue;

        if (!settings_read) {
            settings_read = true;
            const Preset& print_preset = pb->prints.get_edited_preset();
            if (const ConfigOptionFloat* lh = print_preset.config.option<ConfigOptionFloat>("layer_height"))
                layer_height = lh->value;
            lower_bound = project_float(*pb, "mixed_filament_height_lower_bound", lower_bound);
            upper_bound = project_float(*pb, "mixed_filament_height_upper_bound", upper_bound);
        }

        const ColorRGBA& col_a = extruder_colors[mf->component_a - 1];
        const ColorRGBA& col_b = extruder_colors[mf->component_b - 1];

        Slot slot;
        slot.state       = state;
        slot.component_a = mf->component_a;
        slot.component_b = mf->component_b;
        slot.start       = mf->gradient_start;
        slot.end         = mf->gradient_end;
        bool ok          = true;
        for (int p = 0; p < LUT_POINTS && ok; ++p) {
            const double t     = double(p) / double(LUT_POINTS - 1);
            const double share = effective_share_a(mf->gradient_start, mf->gradient_end, t, layer_height, lower_bound, upper_bound);
            if (share < 0.) {
                ok = false; // not split into sub-layers: keep the averaged colour, like before
                break;
            }
            unsigned char r = col_a.r_uchar(), g = col_a.g_uchar(), b = col_a.b_uchar();
            filament_mixer_lerp(col_a.r_uchar(), col_a.g_uchar(), col_a.b_uchar(), col_b.r_uchar(), col_b.g_uchar(), col_b.b_uchar(),
                                float(1. - share), &r, &g, &b);
            // The same adjustment every painted colour gets (keeps black readable).
            const ColorRGBA shown = adjust_color_for_rendering(ColorRGBA(float(r) / 255.f, float(g) / 255.f, float(b) / 255.f, 1.f));
            slot.lut[size_t(p) * 3 + 0] = shown.r();
            slot.lut[size_t(p) * 3 + 1] = shown.g();
            slot.lut[size_t(p) * 3 + 2] = shown.b();
        }
        if (ok)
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

// Vertices (model coordinates) of the painted facets of the gradient states, per model volume.
struct VolumeVertices
{
    uint64_t                         timestamp = 0;
    std::vector<unsigned int>        states;     // gradient states these vertex lists belong to
    std::vector<std::vector<Vec3f>>  vertices;   // one list per entry of `states`
};

struct ObjectRanges
{
    std::vector<uint64_t>                 signature;
    std::vector<GradientPreview::Range>   ranges;
};

std::unordered_map<const ModelVolume*, VolumeVertices>   s_volume_cache;
std::map<std::pair<const ModelObject*, int>, ObjectRanges> s_object_cache;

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

} // namespace

std::vector<GradientPreview::Range> GradientPreview::object_ranges(const ModelObject& object, int instance_idx, const std::vector<Slot>& slots)
{
    std::vector<Range> out(slots.size());
    if (slots.empty() || instance_idx < 0 || size_t(instance_idx) >= object.instances.size())
        return out;

    const Transform3d instance_matrix = object.instances[size_t(instance_idx)]->get_transformation().get_matrix();

    // Cheap fingerprint of everything the result depends on.
    std::vector<uint64_t> signature;
    signature.reserve(32 + object.volumes.size() * 20);
    push_matrix(signature, instance_matrix);
    for (const Slot& s : slots)
        signature.push_back(s.state);
    for (const ModelVolume* mv : object.volumes) {
        if (!mv->is_model_part())
            continue;
        signature.push_back(reinterpret_cast<uintptr_t>(mv));
        signature.push_back(static_cast<uint64_t>(mv->mmu_segmentation_facets.timestamp()));
        push_matrix(signature, mv->get_matrix());
    }

    const auto key = std::make_pair(&object, instance_idx);
    if (auto it = s_object_cache.find(key); it != s_object_cache.end() && it->second.signature == signature && it->second.ranges.size() == slots.size())
        return it->second.ranges;

    if (s_volume_cache.size() > 256)
        s_volume_cache.clear();
    if (s_object_cache.size() > 64)
        s_object_cache.clear();

    for (const ModelVolume* mv : object.volumes) {
        if (!mv->is_model_part() || mv->mmu_segmentation_facets.empty())
            continue;

        // Vertex lists change only with the paint, not with the transformation: keep them per volume.
        VolumeVertices& cached = s_volume_cache[mv];
        const uint64_t ts      = static_cast<uint64_t>(mv->mmu_segmentation_facets.timestamp());
        std::vector<unsigned int> wanted;
        for (const Slot& s : slots)
            wanted.push_back(s.state);
        if (cached.timestamp != ts || cached.states != wanted) {
            cached.timestamp = ts;
            cached.states    = wanted;
            cached.vertices.assign(wanted.size(), {});
            std::vector<indexed_triangle_set> per_state;
            mv->mmu_segmentation_facets.get_facets(*mv, per_state);
            for (size_t i = 0; i < wanted.size(); ++i)
                if (wanted[i] < per_state.size())
                    cached.vertices[i] = std::move(per_state[wanted[i]].vertices);
        }

        const Transform3d world = instance_matrix * mv->get_matrix();
        const double      m20 = world.matrix()(2, 0), m21 = world.matrix()(2, 1), m22 = world.matrix()(2, 2), m23 = world.matrix()(2, 3);
        for (size_t i = 0; i < cached.vertices.size() && i < out.size(); ++i)
            for (const Vec3f& v : cached.vertices[i])
                out[i].add(m20 * v.x() + m21 * v.y() + m22 * v.z() + m23);
    }

    s_object_cache[key] = ObjectRanges{std::move(signature), out};
    return out;
}

void GradientPreview::upload(GLShaderProgram& shader, const std::vector<Slot>& slots, const std::vector<Range>& ranges, bool markers)
{
    std::array<float, MAX_SLOTS * LUT_POINTS * 3> lut{};
    std::array<float, MAX_SLOTS * 2>              heights{};
    for (size_t i = 0; i < slots.size() && i < size_t(MAX_SLOTS); ++i) {
        std::copy(slots[i].lut.begin(), slots[i].lut.end(), lut.begin() + i * LUT_POINTS * 3);
        const Range r = (i < ranges.size() && ranges[i].valid()) ? ranges[i] : Range{0., 1.};
        heights[i * 2]     = float(r.lo);
        heights[i * 2 + 1] = float(r.hi);
    }
    const int lut_loc = shader.get_uniform_location("gradient_lut");
    if (lut_loc >= 0)
        glsafe(::glUniform1fv(lut_loc, GLsizei(lut.size()), lut.data()));
    const int z_loc = shader.get_uniform_location("gradient_z");
    if (z_loc >= 0)
        glsafe(::glUniform2fv(z_loc, GLsizei(MAX_SLOTS), heights.data()));
    shader.set_uniform("gradient_markers", markers);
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
