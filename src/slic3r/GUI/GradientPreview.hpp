#ifndef slic3r_GUI_GradientPreview_hpp_
#define slic3r_GUI_GradientPreview_hpp_

// Preview of "gradient" mixed filaments (Full Spectrum colour mixing) on the 3D model.
//
// A gradient mixed filament is printed as a ramp through 2 to 4 filaments. The preview draws that ramp:
//   * the shaders (gouraud, mm_gouraud, thumbnail) compute the gradient position t of a fragment from a plane (gradient_plane:
//     t = dot(plane.xyz, world position) + plane.w, a repeating one starts again at every whole t) and look the colour up in a small table (gradient_lut),
//   * every gradient, painted or assigned to an object or part, runs from the first to the last place that prints in it,
//     in the direction it is locked to, or straight up from the bed. The slicer uses the same range (GradientField.hpp) and the same course
//     (MixedGradient::GradientCourse).
// Every painted line runs through all colours by itself. The plane of a ramp covers all of them; a line has a number, and
// gradient_lines[number] says how to get from the position on the whole ramp to the one on the line. Number 0 changes nothing.
//
// Everything here runs on the GUI thread.

#include <array>
#include <cstdint>
#include <limits>
#include <vector>

#include "libslic3r/Color.hpp"
#include "libslic3r/GradientField.hpp"
#include "libslic3r/MixedGradient.hpp"
#include "libslic3r/Point.hpp"

namespace Slic3r {

class GLShaderProgram; // defined in GUI/GLShader.hpp, in namespace Slic3r (not Slic3r::GUI)

class ModelObject;
class ModelVolume;

namespace GUI {


class GradientPreview
{
public:
    static constexpr int MAX_SLOTS  = 6; // must match GRADIENT_SLOTS in the shaders
    static constexpr int MAX_LINES  = 96; // must match GRADIENT_LINES in the shaders; number 0 is taken
    // Must match GRADIENT_POINTS in the shaders. 13 evenly spaced points hit every colour of a ramp with 1 to 4 segments
    // (a circle of 4 filaments has 4).
    static constexpr int LUT_POINTS = 13;

    // One gradient mixed filament that can be previewed.
    struct Slot
    {
        unsigned int                      state = 0; // painted state (= filament id) drawn with this ramp
        std::array<float, LUT_POINTS * 3> lut{};     // ramp colours (rgb, 0..1) from the start to the end of one repeat
        MixedGradient::GradientCourse     course;    // without its direction and range, which depend on the object
        bool                              bottom_up = false; // always straight up from the bed
    };

    // Range along the gradient (mm).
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
        Vec4d plane = Vec4d(0., 0., 1., 0.); // t = plane.dot(p), p = (x, y, z, 1) in object coordinates; one repeat is 0..1
        bool  upright = true;                // runs straight up from the bed as the object stands now

        // Empty if all of it has the same range. Otherwise line k has the number first_line + k.
        struct Line { float scale = 1.f, shift = 0.f; };
        std::vector<Line>             lines;
        int                           first_line = 0;
        std::vector<std::vector<int>> line_of_piece; // for every part of the object and every piece of gradient_pieces()
        std::vector<bool>             assigned;      // the part is assigned to this gradient and has one piece only

        // The numbers of the lines of a part, one per piece. Empty if there is nothing to tell apart.
        std::vector<int> line_numbers(size_t volume_idx) const
        {
            std::vector<int> numbers;
            if (!lines.empty() && volume_idx < line_of_piece.size())
                for (const int line : line_of_piece[volume_idx])
                    numbers.emplace_back(first_line + line);
            return numbers;
        }
    };

    // All gradient ramps of the current project. `extruder_colors` = physical filament colours followed by the mixed ones
    // (what get_extruders_colors() returns). Empty when the project has no gradient mixed filament.
    static std::vector<Slot> build_slots(const std::vector<ColorRGBA>& extruder_colors);

    // For lock_gradients(): whether the gradient of a filament of the current project turns with the model.
    static GradientLock lock_rule(unsigned int filament);

    // 1-based slot number for a painted state, 0 when that state has no ramp.
    static int slot_of_state(const std::vector<Slot>& slots, unsigned int state);

    // The course of every slot over one object instance, in the order of `slots`. `bed_matrix` maps object coordinates to
    // the print bed: normally the matrix of the instance, but the one being dragged while the user rotates it. Cached;
    // recomputed only when the paint, the parts, their filaments or the matrix change.
    static std::vector<Ramp> object_ramps(const ModelObject& object, int instance_idx, const Transform3d& bed_matrix, const std::vector<Slot>& slots);

    // The meshes of the pieces that are painted with the gradient of a slot on a part, in the order of line_of_piece.
    static const std::vector<indexed_triangle_set>& pieces(const ModelVolume& volume, const std::vector<Slot>& slots, size_t slot);

    // Sends the ramp colours to the current shader. markers = outline both ends of each ramp.
    static void upload(GLShaderProgram& shader, const std::vector<Slot>& slots, bool markers);
    // Sends the course of the ramps for the next draws. `object_from_world` maps the world positions the volume is drawn
    // at back to object coordinates.
    static void set_ramps(GLShaderProgram& shader, const std::vector<Ramp>& ramps, const Transform3d& object_from_world);
    // Chooses the ramp (1-based, 0 = none) and the number of the line for draws that use a uniform colour.
    static void select_slot(GLShaderProgram& shader, int slot, int line = 0);
    // Back to the default: no ramp, no markers.
    static void reset(GLShaderProgram& shader);
};

} // namespace GUI
} // namespace Slic3r

#endif // slic3r_GUI_GradientPreview_hpp_
