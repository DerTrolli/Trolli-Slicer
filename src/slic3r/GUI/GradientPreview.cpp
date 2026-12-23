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
double GradientPreview::effective_share_a(double start, double end, double t, double layer_height, double lower_bound, double upper_bound,
                                          bool preferred_heights)
{
    if (layer_height <= EPS)
        return -1.;
    const double lo    = std::max(0.01, lower_bound);
    const double hi    = std::max(lo, upper_bound);
    const double share = MixedGradient::two_colour_share(start, end, std::clamp(t, 0., 1.));
    if (!preferred_heights && MixedGradient::too_thin_to_split(layer_height, lo))
        return share; // whole layers of A and B, spread so that they average out to this share
    if (layer_height < 2. * lo - EPS || layer_height > 2. * hi + EPS)
        return -1.; // the layer is not split, so the slicer prints no gradient
    const double h_a_min = std::max(lo, layer_height - hi);
    const double h_a_max = std::min(hi, layer_height - lo);
    if (h_a_min > h_a_max + EPS)
        return -1.;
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
    bool   preferred_heights = false;

    for (unsigned int state = static_cast<unsigned int>(num_physical) + 1; state <= extruder_colors.size() && slots.size() < size_t(MAX_SLOTS); ++state) {
        const MixedFilament* mf = pb->mixed_filaments.mixed_filament_from_id(state, num_physical);
        if (mf == nullptr || !mf->enabled)
            continue;
        std::vector<unsigned int> stops      = gradient_stop_ids(*mf, num_physical);
        const bool                multi_stop = stops.size() >= 3;
        if (!multi_stop && !is_simple_gradient(*mf))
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
            preferred_heights = project_float(*pb, "mixed_color_layer_height_a", 0.) > EPS ||
                                project_float(*pb, "mixed_color_layer_height_b", 0.) > EPS;
        }

        Slot slot;
        slot.state       = state;
        slot.component_a = mf->component_a;
        slot.component_b = mf->component_b;
        slot.start       = mf->gradient_start;
        slot.end         = mf->gradient_end;
        slot.stops       = std::move(stops);
        bool ok          = true;
        for (int p = 0; p < LUT_POINTS && ok; ++p) {
            const double t = double(p) / double(LUT_POINTS - 1);
            // The two filaments mixed at this height and the share of the second one.
            unsigned int first = mf->component_a, second = mf->component_b;
            double       share_second = 0.;
            if (multi_stop) {
                const MixedGradient::Sample sample = MixedGradient::sample(slot.stops, t);
                first        = sample.lower;
                second       = sample.upper;
                share_second = sample.share_upper;
                // A mixed layer keeps to the limits of its two passes, so the ends are not quite pure. Whole layers are,
                // and so is the narrow band around a middle colour (first == second).
                const double share = effective_share_a(1. - share_second, 1. - share_second, t, layer_height, lower_bound, upper_bound,
                                                       preferred_heights);
                const bool whole_layers = !preferred_heights && MixedGradient::too_thin_to_split(layer_height, std::max(0.01, lower_bound));
                if (first != second && share >= 0. && !whole_layers)
                    share_second = 1. - share;
            } else {
                const double share = effective_share_a(mf->gradient_start, mf->gradient_end, t, layer_height, lower_bound, upper_bound,
                                                       preferred_heights);
                if (share < 0.) {
                    ok = false; // not split into sub-layers: keep the averaged colour, like before
                    break;
                }
                share_second = 1. - share;
            }
            const ColorRGBA& col_a = extruder_colors[first - 1];
            const ColorRGBA& col_b = extruder_colors[second - 1];
            unsigned char r = col_a.r_uchar(), g = col_a.g_uchar(), b = col_a.b_uchar();
            if (share_second >= 1.) {
                r = col_b.r_uchar();
                g = col_b.g_uchar();
                b = col_b.b_uchar();
            } else if (first != second && share_second > 0.) // pure colours are shown exactly, without the mixing model
                filament_mixer_lerp(col_a.r_uchar(), col_a.g_uchar(), col_a.b_uchar(), col_b.r_uchar(), col_b.g_uchar(), col_b.b_uchar(),
                                    float(share_second), &r, &g, &b);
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

// Vertices (mesh coordinates) of the painted facets of the gradient states, per model volume.
struct VolumeVertices
{
    uint64_t                         timestamp = 0;
    std::vector<unsigned int>        states;     // gradient states these vertex lists belong to
    std::vector<std::vector<Vec3f>>  vertices;   // one list per entry of `states`
    std::vector<Vec3f>               unpainted;  // facets without paint: they print in the filament of the part
};

// The locked gradients of an object, in object coordinates. Turning, scaling or moving the object does not change them,
// so the paint is not read again while the user drags it.
struct ObjectFields
{
    std::vector<uint64_t>      signature;
    std::vector<GradientField> fields;
};

struct ObjectRamps
{
    std::vector<uint64_t>              signature;
    std::vector<GradientPreview::Ramp> ramps;
};

std::unordered_map<const ModelVolume*, VolumeVertices>    s_volume_cache;
std::unordered_map<const ModelObject*, ObjectFields>      s_field_cache;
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

const VolumeVertices& painted_vertices(const ModelVolume& volume, const std::vector<GradientPreview::Slot>& slots)
{
    // Vertex lists change only with the paint, not with the transformation: keep them per volume.
    VolumeVertices&           cached = s_volume_cache[&volume];
    const uint64_t            ts     = static_cast<uint64_t>(volume.mmu_segmentation_facets.timestamp());
    std::vector<unsigned int> wanted;
    for (const GradientPreview::Slot& s : slots)
        wanted.push_back(s.state);
    if (cached.timestamp != ts || cached.states != wanted) {
        cached.timestamp = ts;
        cached.states    = wanted;
        cached.vertices.assign(wanted.size(), {});
        cached.unpainted.clear();
        std::vector<indexed_triangle_set> per_state;
        volume.mmu_segmentation_facets.get_facets(volume, per_state);
        for (size_t i = 0; i < wanted.size(); ++i)
            if (wanted[i] < per_state.size())
                cached.vertices[i] = std::move(per_state[wanted[i]].vertices);
        if (!per_state.empty())
            cached.unpainted = std::move(per_state.front().vertices);
    }
    return cached;
}

const std::vector<GradientField>& locked_fields(const ModelObject& object, const Transform3d& bed_matrix, const std::vector<GradientPreview::Slot>& slots)
{
    std::vector<uint64_t> signature;
    for (const GradientPreview::Slot& s : slots)
        signature.push_back(s.state);
    for (const ModelVolume* mv : object.volumes) {
        if (!mv->is_model_part())
            continue;
        signature.push_back(reinterpret_cast<uintptr_t>(mv));
        signature.push_back(static_cast<uint64_t>(mv->mmu_segmentation_facets.timestamp()));
        push_matrix(signature, mv->get_matrix());
    }

    ObjectFields& cached = s_field_cache[&object];
    if (cached.signature != signature || cached.fields.size() != slots.size()) {
        cached.signature = std::move(signature);
        cached.fields.clear();
        for (const GradientPreview::Slot& s : slots) {
            GradientField field = painted_gradient_field(object, bed_matrix, int(s.state));
            if (field.valid) { // from bed to object coordinates
                field.c += field.g.dot(bed_matrix.translation());
                field.g = (bed_matrix.linear().transpose() * field.g).eval();
            }
            cached.fields.push_back(field);
        }
    }
    return cached.fields;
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
    for (const Slot& s : slots)
        signature.push_back(s.state);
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
    if (s_field_cache.size() > 64)
        s_field_cache.clear();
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

        const int assigned = slot_of_state(slots, part_filament(*mv)); // 1-based
        if (mv->mmu_segmentation_facets.empty()) {
            if (assigned > 0)
                add_heights(ranges[size_t(assigned) - 1], outline, to_bed);
            continue;
        }
        const VolumeVertices& paint = painted_vertices(*mv, slots);
        for (size_t i = 0; i < slots.size(); ++i) {
            out[i].painted |= !paint.vertices[i].empty();
            add_heights(ranges[i], paint.vertices[i], to_bed);
        }
        if (assigned > 0)
            add_heights(ranges[size_t(assigned) - 1], paint.unpainted, to_bed);
    }

    const std::vector<GradientField>& fields = locked_fields(object, bed_matrix, slots);
    for (size_t i = 0; i < slots.size(); ++i) {
        Ramp& ramp = out[i];
        bool  down = false;
        if (const GradientField& field = fields[i]; field.valid) {
            ramp.locked       = true;
            const Vec3d on_bed = bed_matrix.linear().inverse().transpose() * field.g;
            // the slicer's limit: closer to the vertical than this it mixes whole layers, over all layers of this filament
            if (std::hypot(on_bed.x(), on_bed.y()) > 0.02 * on_bed.norm()) {
                ramp.upright = false;
                ramp.plane   = Vec4d(field.g.x(), field.g.y(), field.g.z(), field.c);
                continue;
            }
            down         = on_bed.z() < 0.;
            ramp.upright = !down;
        }
        // Nothing to go by yet, e.g. during the very first stroke: the height of the object.
        Range range = ranges[i].valid() ? ranges[i] : whole;
        if (!range.valid())
            range = Range{0., 1.};
        if (at_rest && range.hi > 0.)
            range.lo = std::max(range.lo, 0.);
        const double scale = (down ? -1. : 1.) / std::max(range.hi - range.lo, 0.001);
        ramp.plane = bed_matrix.matrix().transpose() * Vec4d(0., 0., scale, -scale * (down ? range.hi : range.lo));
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
        glsafe(::glUniform1fv(lut_loc, GLsizei(lut.size()), lut.data()));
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
