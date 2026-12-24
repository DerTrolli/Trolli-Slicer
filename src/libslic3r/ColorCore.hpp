#ifndef slic3r_ColorCore_hpp_
#define slic3r_ColorCore_hpp_

#include <functional>
#include <vector>

// Trolli Slicer: a closed body in one filament inside of a part, for example an opaque white one, so that neither the infill nor
// the colors of the other side shine through the colored walls and faces. The body is a print region of its own with its own walls
// and its own solid layers at the top and bottom. What is inside of it (infill) may have any color.
namespace Slic3r {

class DynamicPrintConfig;
class ModelObject;
class PrintObject;
class PrintRegionConfig;

namespace ColorCore {

// Is this the region of a body? Those are made by body_config() only.
bool              is_body(const PrintRegionConfig &config);
// The body inside of a region with the option on.
PrintRegionConfig body_config(const PrintRegionConfig &around);
// The filaments (1-based) of all bodies an object will get, for those who ask before the regions are made.
std::vector<int>  filaments(const ModelObject &object, const DynamicPrintConfig &global);
// Move the body from the sliced regions into its own. The last thing that changes the slices.
void              carve(PrintObject &object, const std::function<void()> &throw_on_cancel);
// Solid layers where the body ends at the top and bottom, and in the color around it.
void              close(PrintObject &object, const std::function<void()> &throw_on_cancel);

} // namespace ColorCore
} // namespace Slic3r

#endif // slic3r_ColorCore_hpp_
