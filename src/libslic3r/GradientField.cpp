#include "GradientField.hpp"

#include <limits>
#include <map>
#include <optional>

#include "MixedGradient.hpp"
#include "Model.hpp"

namespace Slic3r {

GradientField painted_gradient_field(const ModelObject &object, const Transform3d &trafo, int state)
{
    GradientField field;
    if (state <= 0)
        return field;

    // the direction: from the first part that has one for this filament
    std::optional<Vec3d> g;
    for (const ModelVolume *volume : object.volumes) {
        if (!volume->is_model_part())
            continue;
        const auto anchors = MixedGradient::parse_anchors(volume->mmu_segmentation_facets.gradient_anchors());
        const auto it      = anchors.find(state);
        if (it == anchors.end())
            continue;
        const Matrix3d linear = (trafo * volume->get_matrix()).linear();
        if (std::abs(linear.determinant()) < EPSILON)
            continue;
        // the locked direction lives in mesh coordinates; a gradient is a plane normal, so it maps with the inverse transpose
        const Vec3d normal = linear.inverse().transpose() * Vec3d(it->second[0], it->second[1], it->second[2]);
        if (normal.norm() > EPSILON) {
            g = normal.normalized();
            break;
        }
    }
    if (!g)
        return field;

    // the stretch: the painted facets of this filament, projected on the direction
    double lo = std::numeric_limits<double>::max();
    double hi = std::numeric_limits<double>::lowest();
    for (const ModelVolume *volume : object.volumes) {
        if (!volume->is_model_part() || volume->mmu_segmentation_facets.empty())
            continue;
        const indexed_triangle_set painted = volume->mmu_segmentation_facets.get_facets(*volume, EnforcerBlockerType(state));
        const Transform3d          matrix  = trafo * volume->get_matrix();
        for (const auto &triangle : painted.indices)
            for (int corner = 0; corner < 3; ++corner) {
                const double v = g->dot(matrix * painted.vertices[triangle(corner)].cast<double>());
                lo             = std::min(lo, v);
                hi             = std::max(hi, v);
            }
    }
    if (hi - lo < 0.01)
        return field;

    field.valid = true;
    field.g     = *g / (hi - lo);
    field.c     = -lo / (hi - lo);
    return field;
}

bool lock_painted_gradients(ModelObject &object, const std::function<bool(int)> &is_gradient)
{
    if (object.instances.empty())
        return false;

    // the directions this object has already, in object coordinates; the first part that has one counts, as above
    std::map<int, Vec3d> locked;
    for (const ModelVolume *volume : object.volumes) {
        if (!volume->is_model_part())
            continue;
        const auto    &used   = volume->mmu_segmentation_facets.get_data().used_states;
        const Matrix3d linear = volume->get_matrix().linear();
        if (std::abs(linear.determinant()) < EPSILON)
            continue;
        for (const auto &[state, d] : MixedGradient::parse_anchors(volume->mmu_segmentation_facets.gradient_anchors()))
            if (size_t(state) < used.size() && used[size_t(state)])
                locked.emplace(state, linear.inverse().transpose() * Vec3d(d[0], d[1], d[2]));
    }
    // the height over the bed of an object point q is e_z . (linear q) = (linear^T e_z) . q
    const Vec3d up = object.instances.front()->get_matrix().linear().transpose() * Vec3d::UnitZ();

    bool changed = false;
    for (ModelVolume *volume : object.volumes) {
        if (!volume->is_model_part())
            continue;
        FacetsAnnotation &paint = volume->mmu_segmentation_facets;
        if (paint.empty() && paint.gradient_anchors().empty())
            continue;
        const auto                        &used = paint.get_data().used_states;
        const MixedGradient::Anchors       old  = MixedGradient::parse_anchors(paint.gradient_anchors());
        MixedGradient::Anchors             now;
        for (size_t state = 1; state < used.size(); ++state) {
            if (!used[state])
                continue;
            // A lock stays while its filament is painted, also while that filament is not a gradient for the moment.
            // Otherwise a model rotated in the meantime would be locked anew, in another direction.
            if (const auto it = old.find(int(state)); it != old.end()) {
                now.emplace(int(state), it->second);
                continue;
            }
            if (!is_gradient(int(state)))
                continue;
            // A part painted later follows the direction the rest of the object has.
            const auto  other = locked.find(int(state));
            const Vec3d d     = volume->get_matrix().linear().transpose() * (other != locked.end() ? other->second : up);
            if (d.norm() > EPSILON) {
                const Vec3d unit = d.normalized();
                now.emplace(int(state), std::array<double, 3>{unit.x(), unit.y(), unit.z()});
            }
        }
        changed |= paint.set_gradient_anchors(MixedGradient::format_anchors(now));
    }
    return changed;
}

} // namespace Slic3r
