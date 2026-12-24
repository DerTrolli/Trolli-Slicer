#pragma once

// Trolli Slicer: over which stretch of an object a gradient runs. Shared by the slicer and the 3D preview, so that both
// show the same colours at the same height.

#include <optional>
#include <utility>
#include <vector>

#include "Point.hpp"

namespace Slic3r {

class ModelObject;
class ModelVolume;

// Points around everything that one part prints in each of `filaments` (1-based ids): the facets painted with it, and
// for the filament the part itself is assigned to, the facets that are not painted. In mesh coordinates, one list per
// entry of `filaments`. The outermost points of a list are those of the surface; inner ones may be missing.
std::vector<std::vector<Vec3f>> gradient_points(const ModelVolume &volume, const std::vector<unsigned int> &filaments);

// Lowest and highest position of these points over all parts of the object along `direction` (a unit vector in the frame
// `trafo` maps to). Nothing if no part prints in this filament.
std::optional<std::pair<double, double>> gradient_extent(const ModelObject &object, const Transform3d &trafo, unsigned int filament,
                                                         const Vec3d &direction);

} // namespace Slic3r
