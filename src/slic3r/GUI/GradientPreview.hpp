#ifndef slic3r_GUI_GradientPreview_hpp_
#define slic3r_GUI_GradientPreview_hpp_

// Preview of "gradient" mixed filaments (Full Spectrum colour mixing) on the 3D model.
//
// A gradient mixed filament is printed as a ramp from one filament to another along the model's height, but its
// painted area used to be drawn in one averaged colour. The preview draws the real ramp instead:
//   * the shaders (gouraud, mm_gouraud) compute a colour from the fragment's height (world Z) with a small colour
//     table (gradient_lut) and the painted height range (gradient_z) supplied here,
//   * the ramp follows the model: rotating it changes which direction the ramp runs, exactly like the slicer does
//     (the slicer applies a gradient along the bed's vertical axis, over the painted layers of the object).
//
// Everything here runs on the GUI thread.

#include <array>
#include <limits>
#include <vector>

#include "libslic3r/Color.hpp"

namespace Slic3r {

class GLShaderProgram; // defined in GUI/GLShader.hpp, in namespace Slic3r (not Slic3r::GUI)

class ModelObject;

namespace GUI {


class GradientPreview
{
public:
    static constexpr int MAX_SLOTS  = 6; // must match GRADIENT_SLOTS in the shaders
    static constexpr int LUT_POINTS = 6; // must match GRADIENT_POINTS in the shaders

    // One gradient mixed filament that can be previewed.
    struct Slot
    {
        unsigned int                      state = 0; // painted state (= filament id) drawn with this ramp
        std::array<float, LUT_POINTS * 3> lut{};     // ramp colours (rgb, 0..1) from the 0 % end to the 100 % end
        // What the ramp was built from: used by tests and diagnostics.
        unsigned int component_a = 0;
        unsigned int component_b = 0;
        float        start       = 0.f; // share of filament A at the lowest painted layer
        float        end         = 0.f; // share of filament A at the highest painted layer
    };

    // Height range (world Z, mm) covered by the painted facets of one ramp.
    struct Range
    {
        double lo = std::numeric_limits<double>::max();
        double hi = std::numeric_limits<double>::lowest();
        bool   valid() const { return hi >= lo; }
        void   add(double z)
        {
            lo = std::min(lo, z);
            hi = std::max(hi, z);
        }
    };

    // Share of filament A that the slicer really prints at gradient position t (0..1), after its layer-height limits.
    // Returns a negative value when the slicer would not split the layers at all (no gradient is printed then).
    static double effective_share_a(double start, double end, double t, double layer_height, double lower_bound, double upper_bound);

    // All gradient ramps of the current project. `extruder_colors` = physical filament colours followed by the mixed ones
    // (what get_extruders_colors() returns). Empty when the project has no gradient mixed filament.
    static std::vector<Slot> build_slots(const std::vector<ColorRGBA>& extruder_colors);

    // 1-based slot number for a painted state, 0 when that state has no ramp.
    static int slot_of_state(const std::vector<Slot>& slots, unsigned int state);

    // Painted height range of every slot over all model parts of one object instance (cached; recomputed only
    // when the paint, the parts or the instance transformation change). Same order as `slots`.
    static std::vector<Range> object_ranges(const ModelObject& object, int instance_idx, const std::vector<Slot>& slots);

    // Sends the ramps and their height ranges to the current shader. markers = outline both ends of each ramp.
    static void upload(GLShaderProgram& shader, const std::vector<Slot>& slots, const std::vector<Range>& ranges, bool markers);
    // Chooses the ramp (1-based, 0 = none) for draws that use a uniform colour.
    static void select_slot(GLShaderProgram& shader, int slot);
    // Back to the default: no ramp, no markers.
    static void reset(GLShaderProgram& shader);
};

} // namespace GUI
} // namespace Slic3r

#endif // slic3r_GUI_GradientPreview_hpp_
