#pragma once

// Trolli Slicer: over which stretch of an object a gradient runs, and in which direction. Shared by the slicer and the 3D
// preview, so that both show the same colours at the same place.

#include <functional>
#include <optional>
#include <string>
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

// The direction the gradient `filament` is locked to in this object, as a unit vector in the frame `trafo` maps object
// coordinates to. All lines and parts of one gradient in an object share it: the first part that prints in this filament
// and has a lock decides. Nothing if there is none; the gradient then runs straight up from the bed.
std::optional<Vec3d> gradient_direction(const ModelObject &object, const Transform3d &trafo, unsigned int filament);

enum class GradientLock
{
    Keep,   // not a gradient at the moment: leave a lock as it is, set none
    Lock,   // turns with the model
    Release // always runs up from the bed
};

// Locks every gradient that is painted on or assigned to a part of `object` and has no direction yet: to the one it has in
// another part, else to "up" as the first instance stands now. `rule` says what to do for a filament. A lock stays while
// its filament is in use; `drop_unused` removes the others. Returns true if a part has changed.
bool lock_gradients(ModelObject &object, const std::function<GradientLock(unsigned int)> &rule, bool drop_unused);

// The locks of a part for a new mesh of it whose points are `linear` times the old ones.
std::string transformed_gradient_anchors(const std::string &anchors, const Matrix3d &linear);

} // namespace Slic3r
