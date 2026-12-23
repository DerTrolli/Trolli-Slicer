#pragma once

// Trolli Slicer: the direction and extent of a painted gradient that is locked to the model. Shared by the slicer and
// the 3D preview, so that both run the gradient over the same stretch in the same direction.

#include "libslic3r.h"
#include "Point.hpp"

namespace Slic3r {

class ModelObject;

struct GradientField
{
    bool   valid = false;
    Vec3d  g     = Vec3d::Zero(); // gradient position t = g.dot(p) + c, p in the frame given by `trafo`
    double c     = 0.;

    double t_at(const Vec3d &p) const { return g.dot(p) + c; }
};

// Field of one painted filament id over all model parts of `object`. `trafo` maps object coordinates to the frame the
// result is wanted in (the slicer: PrintObject::trafo_centered(); the preview: the instance's world matrix). t runs from
// 0 to 1 over the painted facets, along the locked direction. Invalid when nothing is painted with `state` or no part
// carries a locked direction for it (then the gradient simply runs along the bed's vertical axis).
GradientField painted_gradient_field(const ModelObject &object, const Transform3d &trafo, int state);

// Locks every painted gradient filament that has no direction yet to "up" as the first instance stands now, or to the
// direction it already has in another part of the object, and drops directions of filaments no longer painted.
// `is_gradient(state)` tells which painted ids are gradients; a direction that exists stays even if its id is none.
// Returns true when a paint annotation changed.
bool lock_painted_gradients(ModelObject &object, const std::function<bool(int)> &is_gradient);

} // namespace Slic3r
