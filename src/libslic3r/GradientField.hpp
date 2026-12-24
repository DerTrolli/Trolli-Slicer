#pragma once

// Trolli Slicer: over which stretch of an object a gradient runs, and in which direction. Shared by the slicer and the 3D
// preview, so that both show the same colours at the same place.

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Point.hpp"
#include "TriangleMesh.hpp"

namespace Slic3r {

class ModelObject;
class ModelVolume;

// Points around everything that one part prints in each of `filaments` (1-based ids): the facets painted with it, and
// for the filament the part itself is assigned to, the facets that are not painted. In mesh coordinates, one list per
// entry of `filaments`. The outermost points of a list are those of the surface; inner ones may be missing.
std::vector<std::vector<Vec3f>> gradient_points(const ModelVolume &volume, const std::vector<unsigned int> &filaments);

// Every painted line of a gradient runs through all of its colours by itself (step 5 of the gradient plan). What a part has
// of one gradient: the connected patches painted with it. A part that is assigned to the gradient is one piece, together with
// everything that is painted with it on that part; that piece has only the points from gradient_points(), no facets.
struct GradientPieces
{
    bool                              assigned = false;
    std::vector<indexed_triangle_set> pieces; // mesh coordinates
};
GradientPieces gradient_pieces(const ModelVolume &volume, unsigned int filament);

// The preview has room for so many. Paint in more pieces is a texture rather than lines, and shares one range.
inline constexpr size_t MAX_GRADIENT_LINES = 48;

struct GradientLine
{
    double lo = 0., hi = 0.;                       // from where to where it runs along the direction of the gradient
    std::vector<std::pair<size_t, size_t>> pieces; // which part (index in `parts`), which piece of it
    std::optional<Vec3d> direction;                // a flat patch runs along this one instead, lo and hi count along it
};

// Sorts the pieces of all parts of an object into lines. `trafos` map each part to the frame of `direction`.
//  - All parts assigned to the gradient are one line together, so that an object made of several parts has no seams.
//  - Every patch painted on another part is a line.
//  - A patch that is flat against the direction of the gradient, such as a painted top or bottom face, has no room for its
//    colours that way. It runs across, along that axis of the part on which it is longest.
//  - Specks, which are too small for that as well, take the colours of the nearest line.
std::vector<GradientLine> gradient_lines(const std::vector<const GradientPieces*> &parts, const std::vector<Transform3d> &trafos, const Vec3d &direction);
std::vector<GradientLine> gradient_lines(const std::vector<GradientPieces> &parts, const std::vector<Transform3d> &trafos, const Vec3d &direction);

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
