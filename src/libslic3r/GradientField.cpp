#include "GradientField.hpp"

#include <algorithm>
#include <limits>

#include "Model.hpp"

namespace Slic3r {

std::vector<std::vector<Vec3f>> gradient_points(const ModelVolume &volume, const std::vector<unsigned int> &filaments)
{
    std::vector<std::vector<Vec3f>> points(filaments.size());
    if (!volume.is_model_part())
        return points;
    const unsigned int own = unsigned(std::max(volume.extruder_id(), 1));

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

} // namespace Slic3r
