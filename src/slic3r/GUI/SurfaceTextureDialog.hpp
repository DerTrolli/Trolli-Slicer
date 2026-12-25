#pragma once

// Trolli Slicer: the settings of a relief on the surface of a part (experimental), see libslic3r/SurfaceTexture.hpp

#include <vector>

#include "GUI_Utils.hpp"
#include "libslic3r/SurfaceTexture.hpp"

class CheckBox;
class ComboBox;
class wxStaticText;
class wxTextCtrl;

namespace Slic3r { namespace GUI {

class SurfaceTextureDialog : public DPIDialog
{
public:
    // area, flat_area: of the surface and of its flat bottoms and tops, for the expected number of triangles.
    // filaments: numbers that are painted
    SurfaceTextureDialog(wxWindow *parent, double area, double flat_area, const std::vector<int> &filaments);

    const SurfaceTextureParams &params() const { return m_params; }
    const HeightMap            &height_map() const { return m_map; }

protected:
    void on_dpi_changed(const wxRect &suggested_rect) override {}

private:
    wxTextCtrl *add_number(wxSizer *sizer, const wxString &label, const wxString &unit, double value);
    CheckBox   *add_check(wxSizer *sizer, const wxString &label, bool value);
    bool        read_values(); // false and a message if something is wrong
    void        update_count();
    bool        load_picture();

    SurfaceTextureParams m_params;
    HeightMap            m_map;
    double               m_area;
    double               m_flat_area;
    std::vector<int>     m_filaments;

    ComboBox     *m_pattern;
    ComboBox     *m_where;
    wxTextCtrl   *m_tile;
    wxTextCtrl   *m_depth;
    wxTextCtrl   *m_rotation;
    wxTextCtrl   *m_edge;
    wxTextCtrl   *m_fade;
    CheckBox     *m_invert;
    CheckBox     *m_flat_ends;
    wxStaticText *m_count;
};

}} // namespace Slic3r::GUI
