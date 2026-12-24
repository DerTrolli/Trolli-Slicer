#include "GradientField.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <set>

#include "MixedGradient.hpp"
#include "Model.hpp"

namespace Slic3r {

namespace {

unsigned int own_filament(const ModelVolume &volume) { return unsigned(std::max(volume.extruder_id(), 1)); }

// painted with this filament somewhere, or assigned to it
bool prints_in(const ModelVolume &volume, unsigned int filament)
{
    if (own_filament(volume) == filament)
        return true;
    const auto &used = volume.mmu_segmentation_facets.get_data().used_states;
    return !volume.mmu_segmentation_facets.empty() && size_t(filament) < used.size() && used[filament];
}

// A gradient is a set of planes, so its direction is a plane normal and maps with the inverse transpose.
std::optional<Vec3d> map_direction(const Matrix3d &linear, const Vec3d &direction)
{
    if (std::abs(linear.determinant()) < 1e-12)
        return std::nullopt;
    const Vec3d mapped = linear.inverse().transpose() * direction;
    const double length = mapped.norm();
    if (!std::isfinite(length) || length < 1e-12)
        return std::nullopt;
    return Vec3d(mapped / length);
}

} // namespace

std::vector<std::vector<Vec3f>> gradient_points(const ModelVolume &volume, const std::vector<unsigned int> &filaments)
{
    std::vector<std::vector<Vec3f>> points(filaments.size());
    if (!volume.is_model_part())
        return points;
    const unsigned int own = own_filament(volume);

    if (volume.mmu_segmentation_facets.empty()) {
        for (size_t i = 0; i < filaments.size(); ++i)
            if (filaments[i] == own) {
                // the hull has the same outermost points as the mesh, and far fewer of them
                const bool has_hull = volume.get_convex_hull_shared_ptr() != nullptr && !volume.get_convex_hull().empty();
                points[i] = has_hull ? volume.get_convex_hull().its.vertices : volume.mesh().its.vertices;
            }
        return points;
    }

    // One mesh per paint state, state 0 is the unpainted rest. Its vertices are the ones its facets use, no others.
    std::vector<indexed_triangle_set> per_state;
    volume.mmu_segmentation_facets.get_facets(volume, per_state);
    for (size_t i = 0; i < filaments.size(); ++i) {
        if (filaments[i] < per_state.size() && filaments[i] > 0)
            points[i] = per_state[filaments[i]].vertices;
        if (filaments[i] == own && !per_state.empty())
            points[i].insert(points[i].end(), per_state.front().vertices.begin(), per_state.front().vertices.end());
    }
    return points;
}

std::optional<std::pair<double, double>> gradient_extent(const ModelObject &object, const Transform3d &trafo, unsigned int filament,
                                                         const Vec3d &direction)
{
    double lo = std::numeric_limits<double>::max();
    double hi = std::numeric_limits<double>::lowest();
    for (const ModelVolume *volume : object.volumes) {
        const Transform3d matrix = trafo * volume->get_matrix();
        const std::vector<std::vector<Vec3f>> points = gradient_points(*volume, {filament}); // must outlive the loop
        for (const Vec3f &point : points.front()) {
            const double along = direction.dot(matrix * point.cast<double>());
            lo = std::min(lo, along);
            hi = std::max(hi, along);
        }
    }
    if (hi < lo)
        return std::nullopt;
    return std::make_pair(lo, hi);
}

std::optional<Vec3d> gradient_direction(const ModelObject &object, const Transform3d &trafo, unsigned int filament)
{
    for (const ModelVolume *volume : object.volumes) {
        if (!volume->is_model_part() || volume->mmu_segmentation_facets.gradient_anchors().empty() || !prints_in(*volume, filament))
            continue;
        const MixedGradient::Anchors anchors = MixedGradient::parse_anchors(volume->mmu_segmentation_facets.gradient_anchors());
        const auto                   it      = anchors.find(int(filament));
        if (it == anchors.end())
            continue;
        const Matrix3d linear = (trafo * volume->get_matrix()).linear();
        if (const auto direction = map_direction(linear, Vec3d(it->second[0], it->second[1], it->second[2])))
            return direction;
    }
    return std::nullopt;
}

bool lock_gradients(ModelObject &object, const std::function<GradientLock(unsigned int)> &rule, bool drop_unused)
{
    if (object.instances.empty())
        return false;

    // the directions this object has already, in object coordinates; the first part counts, as above
    std::map<unsigned int, Vec3d> locked;
    for (const ModelVolume *volume : object.volumes)
        if (volume->is_model_part())
            for (const auto &[id, d] : MixedGradient::parse_anchors(volume->mmu_segmentation_facets.gradient_anchors()))
                if (prints_in(*volume, unsigned(id)))
                    if (const auto direction = map_direction(volume->get_matrix().linear(), Vec3d(d[0], d[1], d[2])))
                        locked.emplace(unsigned(id), *direction);
    // The height over the bed of an object point q is e_z . (linear q) = (linear^T e_z) . q
    const Vec3d up = object.instances.front()->get_matrix().linear().transpose() * Vec3d::UnitZ();

    bool changed = false;
    for (ModelVolume *volume : object.volumes) {
        if (!volume->is_model_part())
            continue;
        FacetsAnnotation            &paint = volume->mmu_segmentation_facets;
        const MixedGradient::Anchors old   = MixedGradient::parse_anchors(paint.gradient_anchors());
        MixedGradient::Anchors       now;

        std::set<unsigned int> in_use{own_filament(*volume)};
        if (!paint.empty()) {
            const auto &used = paint.get_data().used_states;
            for (size_t id = 1; id < used.size(); ++id)
                if (used[id])
                    in_use.insert(unsigned(id));
        }
        if (!drop_unused)
            for (const auto &[id, d] : old)
                if (in_use.count(unsigned(id)) == 0)
                    now.emplace(id, d);
        for (const unsigned int id : in_use) {
            const GradientLock what = rule(id);
            if (what == GradientLock::Release)
                continue;
            // A lock stays, also while its filament is no gradient for the moment. Otherwise a model that was turned in the
            // meantime would be locked anew, in another direction.
            if (const auto it = old.find(int(id)); it != old.end()) {
                now.emplace(int(id), it->second);
                continue;
            }
            if (what != GradientLock::Lock)
                continue;
            // A part painted or added later follows the direction the rest of the object has.
            const auto  other = locked.find(id);
            const Vec3d d     = volume->get_matrix().linear().transpose() * (other != locked.end() ? other->second : up);
            if (const double length = d.norm(); std::isfinite(length) && length > 1e-12)
                now.emplace(int(id), std::array<double, 3>{d.x() / length, d.y() / length, d.z() / length});
        }
        changed |= paint.set_gradient_anchors(MixedGradient::format_anchors(now));
    }
    return changed;
}

std::string transformed_gradient_anchors(const std::string &anchors, const Matrix3d &linear)
{
    MixedGradient::Anchors out;
    for (const auto &[id, d] : MixedGradient::parse_anchors(anchors))
        if (const auto direction = map_direction(linear, Vec3d(d[0], d[1], d[2])))
            out.emplace(id, std::array<double, 3>{direction->x(), direction->y(), direction->z()});
    return MixedGradient::format_anchors(out);
}

} // namespace Slic3r
