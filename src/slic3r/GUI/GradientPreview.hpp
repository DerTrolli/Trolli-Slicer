#ifndef slic3r_GUI_GradientPreview_hpp_
#define slic3r_GUI_GradientPreview_hpp_

// Preview of "gradient" mixed filaments (Full Spectrum colour mixing) on the 3D model.
//
// A gradient mixed filament is printed as a ramp through 2 to 4 filaments. The preview draws that ramp:
//   * the shaders (gouraud, mm_gouraud) compute the gradient position t of a fragment from a plane (gradient_plane:
//     t = dot(plane.xyz, world position) + plane.w) and look the colour up in a small table (gradient_lut),
//   * a painted gradient is locked to the model (see GradientField.hpp), so its plane turns with the object,
//   * a gradient that is only assigned to an object or part, or painted without a lock, always runs from the bottom to
//     the top as the object stands on the bed.
// The slicer has one gradient per filament and object, so there is one plane per ramp and object, too.
//
// Everything here runs on the GUI thread.

#include <array>
#include <limits>
#include <vector>

#include "libslic3r/Color.hpp"
#include "libslic3r/Point.hpp"

namespace Slic3r {

class GLShaderProgram; // defined in GUI/GLShader.hpp, in namespace Slic3r (not Slic3r::GUI)

class ModelObject;

namespace GUI {


class GradientPreview
{
public:
    static constexpr int MAX_SLOTS  = 6; // must match GRADIENT_SLOTS in the shaders
    // Must match GRADIENT_POINTS in the shaders. 7 evenly spaced points hit every colour of a 2, 3 or 4 colour ramp.
    static constexpr int LUT_POINTS = 7;

    // One gradient mixed filament that can be previewed.
    struct Slot
    {
        unsigned int                      state = 0; // painted state (= filament id) drawn with this ramp
        std::array<float, LUT_POINTS * 3> lut{};     // ramp colours (rgb, 0..1) from the 0 % end to the 100 % end
        std::vector<unsigned int>         stops;     // filament ids from the bottom of the ramp to its top (2 to 4)
        // What a two-filament ramp was built from (with more filaments only `stops` describes the ramp).
        unsigned int component_a = 0;
        unsigned int component_b = 0;
        float        start       = 0.f; // share of filament A at the 0 % end
        float        end         = 0.f; // share of filament A at the 100 % end
    };

    // Height range (mm above the bed).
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

    // How one ramp runs over one object.
    struct Ramp
    {
        Vec4d plane   = Vec4d(0., 0., 1., 0.); // t = plane.dot(p), p = (x, y, z, 1) in object coordinates
        bool  painted = false;                 // the object has facets painted with this filament
        bool  locked  = false;                 // ... and their gradient is locked to the model
        bool  upright = true;                  // runs straight up from the bed right now
    };

    // Share of filament A that the slicer really prints at gradient position t (0..1), after its layer-height limits.
    // On layers too thin to split it alternates whole layers instead (not with preferred A/B heights), which reaches the
    // full range. Returns a negative value when no gradient is printed at all.
    static double effective_share_a(double start, double end, double t, double layer_height, double lower_bound, double upper_bound,
                                    bool preferred_heights);

    // All gradient ramps of the current project. `extruder_colors` = physical filament colours followed by the mixed ones
    // (what get_extruders_colors() returns). Empty when the project has no gradient mixed filament.
    static std::vector<Slot> build_slots(const std::vector<ColorRGBA>& extruder_colors);

    // 1-based slot number for a painted state, 0 when that state has no ramp.
    static int slot_of_state(const std::vector<Slot>& slots, unsigned int state);

    // The course of every slot over one object instance, in the order of `slots`. `bed_matrix` maps object coordinates to
    // the print bed: normally the matrix of the instance, but the one being dragged while the user rotates it. Cached;
    // recomputed only when the paint, the locks, the parts, their filaments or the matrix change.
    static std::vector<Ramp> object_ramps(const ModelObject& object, int instance_idx, const Transform3d& bed_matrix, const std::vector<Slot>& slots);

    // Sends the ramp colours to the current shader. markers = outline both ends of each ramp.
    static void upload(GLShaderProgram& shader, const std::vector<Slot>& slots, bool markers);
    // Sends the course of the ramps for the next draws. `object_from_world` maps the world positions the volume is drawn
    // at back to object coordinates.
    static void set_ramps(GLShaderProgram& shader, const std::vector<Ramp>& ramps, const Transform3d& object_from_world);
    // Chooses the ramp (1-based, 0 = none) for draws that use a uniform colour.
    static void select_slot(GLShaderProgram& shader, int slot);
    // Back to the default: no ramp, no markers.
    static void reset(GLShaderProgram& shader);
};

} // namespace GUI
} // namespace Slic3r

#endif // slic3r_GUI_GradientPreview_hpp_
