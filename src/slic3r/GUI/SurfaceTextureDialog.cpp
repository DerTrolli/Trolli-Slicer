#include "SurfaceTextureDialog.hpp"

#include <algorithm>
#include <cmath>

#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/image.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include "GUI_App.hpp"
#include "I18N.hpp"
#include "MsgDialog.hpp"
#include "format.hpp"
#include "Widgets/CheckBox.hpp"
#include "Widgets/ComboBox.hpp"
#include "Widgets/DialogButtons.hpp"
#include "Widgets/Label.hpp"
#include "libslic3r/AppConfig.hpp"

namespace Slic3r { namespace GUI {

namespace {
const char *SECTION = "surface_texture"; // the last values, in the settings of the program

double last_value(const char *key, double fallback)
{
    double value;
    return wxString::FromUTF8(wxGetApp().app_config->get(SECTION, key)).ToCDouble(&value) ? value : fallback;
}
} // namespace

SurfaceTextureDialog::SurfaceTextureDialog(wxWindow *parent, double area, double flat_area, const std::vector<int> &filaments)
    : DPIDialog(parent, wxID_ANY, _L("Surface texture (experimental)"), wxDefaultPosition, wxDefaultSize, wxCAPTION | wxCLOSE_BOX), m_area(area), m_flat_area(flat_area), m_filaments(filaments)
{
    SetBackgroundColour(*wxWHITE);
    SetFont(Label::Body_14);

    auto *sizer = new wxBoxSizer(wxVERTICAL);
    auto *info  = new wxStaticText(this, wxID_ANY, _L("Changes the shape of the model: the picture becomes a relief on its surface. White stands out, black stays where it is. "
                                                      "What you painted stays. Use Undo to go back."));
    info->Wrap(FromDIP(420));
    sizer->Add(info, 0, wxALL, FromDIP(10));

    auto *grid  = new wxFlexGridSizer(3, FromDIP(6), FromDIP(12));
    auto  label = [this, grid](const wxString &text) { grid->Add(new wxStaticText(this, wxID_ANY, text), 0, wxALIGN_CENTER_VERTICAL); };

    label(_L("Pattern"));
    m_pattern = new ComboBox(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(180), -1), 0, nullptr, wxCB_READONLY);
    for (const wxString &name : {_L("Ribs"), _L("Waves"), _L("Knurl"), _L("Bumps"), _L("Noise"), _L("Picture from a file")})
        m_pattern->Append(name);
    // A picture has to be chosen again each time.
    m_pattern->SetSelection(std::clamp(int(last_value("pattern", 0.)), 0, int(TexturePattern::Count) - 1));
    m_pattern->Bind(wxEVT_COMBOBOX, [this](wxCommandEvent &event) {
        event.Skip();
        if (m_pattern->GetSelection() == int(TexturePattern::Count) && !load_picture())
            m_pattern->SetSelection(0);
    });
    grid->Add(m_pattern);
    grid->AddSpacer(0);

    label(_L("Where"));
    m_where = new ComboBox(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(180), -1), 0, nullptr, wxCB_READONLY);
    m_where->Append(_L("Everywhere"));
    for (int filament : m_filaments)
        m_where->Append(format_wxstr(_L("Painted with filament %1%"), filament));
    m_where->SetSelection(0);
    grid->Add(m_where);
    grid->AddSpacer(0);

    m_tile      = add_number(grid, _L("Size of one repeat"), _L("mm"), last_value("tile", m_params.tile));
    m_depth     = add_number(grid, _L("Depth"), _L("mm"), last_value("depth", m_params.depth));
    m_rotation  = add_number(grid, _L("Rotation"), wxString::FromUTF8("°"), last_value("rotation", m_params.rotation));
    m_edge      = add_number(grid, _L("Size of the triangles"), _L("mm"), last_value("edge", m_params.edge));
    m_fade      = add_number(grid, _L("Soft border"), _L("mm"), last_value("fade", m_params.fade));
    m_invert    = add_check(grid, _L("Swap black and white"), last_value("invert", 0.) != 0.);
    m_flat_ends = add_check(grid, _L("Keep flat bottom and top smooth"), last_value("keep_flat_ends", 1.) != 0.);
    sizer->Add(grid, 0, wxLEFT | wxRIGHT, FromDIP(10));

    m_count = new wxStaticText(this, wxID_ANY, wxEmptyString);
    sizer->Add(m_count, 0, wxALL | wxEXPAND, FromDIP(10));
    m_edge->Bind(wxEVT_TEXT, [this](wxCommandEvent &event) {
        event.Skip();
        update_count();
    });
    m_flat_ends->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &event) {
        event.Skip();
        update_count();
    });
    update_count();

    auto *buttons = new DialogButtons(this, {"OK", "Cancel"});
    buttons->GetOK()->SetLabel(_L("Apply"));
    buttons->GetOK()->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        if (read_values())
            EndModal(wxID_OK);
    });
    buttons->GetCANCEL()->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { EndModal(wxID_CANCEL); });
    sizer->Add(buttons, 0, wxEXPAND);

    SetSizer(sizer);
    Layout();
    sizer->Fit(this);
    CentreOnParent();
    wxGetApp().UpdateDlgDarkUI(this);
}

wxTextCtrl *SurfaceTextureDialog::add_number(wxSizer *sizer, const wxString &label, const wxString &unit, double value)
{
    sizer->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto *text = new wxTextCtrl(this, wxID_ANY, wxString::FromCDouble(value), wxDefaultPosition, wxSize(FromDIP(180), -1));
    sizer->Add(text);
    sizer->Add(new wxStaticText(this, wxID_ANY, unit), 0, wxALIGN_CENTER_VERTICAL);
    return text;
}

CheckBox *SurfaceTextureDialog::add_check(wxSizer *sizer, const wxString &label, bool value)
{
    sizer->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto *box = new ::CheckBox(this);
    box->SetValue(value);
    sizer->Add(box);
    sizer->AddSpacer(0);
    return box;
}

static bool read_number(const wxTextCtrl *text, double &value)
{
    wxString s = text->GetValue();
    s.Replace(",", ".");
    s.Trim().Trim(false);
    return s.ToCDouble(&value) && std::isfinite(value);
}

void SurfaceTextureDialog::update_count()
{
    double       edge;
    const double area = m_area - (m_flat_ends->GetValue() ? m_flat_area : 0.);
    // Measured: about 6 / edge^2 per mm2, as only edges that are too long are halved.
    m_count->SetLabel(read_number(m_edge, edge) && edge >= 0.1 ? format_wxstr(_L("About %1% triangles, at most %2%"), (long long) (6. * area / (edge * edge)), m_params.max_triangles) :
                                                                 wxString());
}

bool SurfaceTextureDialog::load_picture()
{
    wxFileDialog dialog(this, _L("Choose a picture"), wxEmptyString, wxEmptyString, _L("Pictures") + " (*.png;*.jpg;*.jpeg;*.bmp)|*.png;*.jpg;*.jpeg;*.bmp",
                        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialog.ShowModal() != wxID_OK)
        return false;
    wxImage image;
    {
        wxLogNull no_messages;
        image.LoadFile(dialog.GetPath());
    }
    if (!image.IsOk() || image.GetWidth() < 2 || image.GetHeight() < 2) {
        MessageDialog(this, _L("This picture could not be read."), _L("Surface texture (experimental)"), wxOK | wxICON_WARNING).ShowModal();
        return false;
    }
    if (const int larger = std::max(image.GetWidth(), image.GetHeight()); larger > 2048)
        image.Rescale(std::max(2, image.GetWidth() * 2048 / larger), std::max(2, image.GetHeight() * 2048 / larger), wxIMAGE_QUALITY_HIGH);
    m_map        = {};
    m_map.width  = image.GetWidth();
    m_map.height = image.GetHeight();
    m_map.pixels.resize(size_t(m_map.width) * m_map.height);
    const unsigned char *rgb = image.GetData();
    for (size_t i = 0; i < m_map.pixels.size(); ++i)
        m_map.pixels[i] = uint8_t(std::lround(0.299 * rgb[3 * i] + 0.587 * rgb[3 * i + 1] + 0.114 * rgb[3 * i + 2]));
    return true;
}

bool SurfaceTextureDialog::read_values()
{
    struct Field
    {
        const wxTextCtrl *text;
        double           &value;
        double            lowest, highest;
        const char       *key;
        wxString          name;
    };
    for (const Field &field : {Field{m_tile, m_params.tile, 0.5, 500., "tile", _L("Size of one repeat")}, Field{m_depth, m_params.depth, 0.05, 5., "depth", _L("Depth")},
                               Field{m_rotation, m_params.rotation, -360., 360., "rotation", _L("Rotation")}, Field{m_edge, m_params.edge, 0.1, 5., "edge", _L("Size of the triangles")},
                               Field{m_fade, m_params.fade, 0., 50., "fade", _L("Soft border")}}) {
        if (!read_number(field.text, field.value) || field.value < field.lowest || field.value > field.highest) {
            MessageDialog(this, format_wxstr(_L("%1%: please enter a number from %2% to %3%."), field.name, field.lowest, field.highest), _L("Surface texture (experimental)"),
                          wxOK | wxICON_WARNING)
                .ShowModal();
            return false;
        }
        wxGetApp().app_config->set(SECTION, field.key, into_u8(wxString::FromCDouble(field.value)));
    }
    m_params.invert         = m_invert->GetValue();
    m_params.keep_flat_ends = m_flat_ends->GetValue();
    m_params.filament       = m_where->GetSelection() > 0 ? m_filaments[m_where->GetSelection() - 1] : 0;
    const int pattern       = m_pattern->GetSelection();
    if (pattern < int(TexturePattern::Count))
        m_map = make_texture_pattern(TexturePattern(std::max(0, pattern)));
    wxGetApp().app_config->set(SECTION, "pattern", std::to_string(std::max(0, pattern)));
    wxGetApp().app_config->set(SECTION, "invert", m_params.invert ? std::string("1") : std::string("0"));
    wxGetApp().app_config->set(SECTION, "keep_flat_ends", m_params.keep_flat_ends ? std::string("1") : std::string("0"));
    return true;
}

}} // namespace Slic3r::GUI
