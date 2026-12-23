#include "GLGizmoMmuSegmentation.hpp"

#include "slic3r/GUI/GLCanvas3D.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/ImGuiWrapper.hpp"
#include "slic3r/GUI/Camera.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/BitmapCache.hpp"
#include "slic3r/GUI/format.hpp"
#include "slic3r/GUI/GUI_ObjectList.hpp"
#include "slic3r/GUI/GradientPreview.hpp"
#include "slic3r/GUI/NotificationManager.hpp"
#include "slic3r/GUI/GUI.hpp"
#include "slic3r/GUI/Gizmos/GLGizmosCommon.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/Model.hpp"
#include "slic3r/Utils/UndoRedo.hpp"


#include <GL/glew.h>
#include <algorithm>
#include <array>
#include <functional>
#include <limits>
#include <boost/log/trivial.hpp>

namespace Slic3r::GUI {

static inline void show_notification_extruders_limit_exceeded()
{
    wxGetApp()
        .plater()
        ->get_notification_manager()
        ->push_notification(NotificationType::MmSegmentationExceededExtrudersLimit, NotificationManager::NotificationLevel::PrintInfoNotificationLevel,
                            GUI::format(_L("Filament count exceeds the maximum number that painting tool supports. Only the "
                                           "first %1% filaments will be available in painting tool."), GLGizmoMmuSegmentation::EXTRUDERS_LIMIT));
}

// --- Gradient rendering helpers (ported from MixedFilamentBadge) ---

static ImU32 interpolate_ImU32(ImU32 c0, ImU32 c1, double t)
{
    t = std::max(0.0, std::min(1.0, t));
    int r = int(((c0 >> IM_COL32_R_SHIFT) & 0xFF) * (1.0 - t) + ((c1 >> IM_COL32_R_SHIFT) & 0xFF) * t);
    int g = int(((c0 >> IM_COL32_G_SHIFT) & 0xFF) * (1.0 - t) + ((c1 >> IM_COL32_G_SHIFT) & 0xFF) * t);
    int b = int(((c0 >> IM_COL32_B_SHIFT) & 0xFF) * (1.0 - t) + ((c1 >> IM_COL32_B_SHIFT) & 0xFF) * t);
    return IM_COL32(r, g, b, 255);
}

static float bT601_luminance(ImU32 c)
{
    float r = ((c >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f;
    float g = ((c >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f;
    float b = ((c >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f;
    return 0.299f * r + 0.587f * g + 0.114f * b;
}

static bool very_light(ImU32 c)
{
    return ((c >> IM_COL32_R_SHIFT) & 0xFF) > 224
        && ((c >> IM_COL32_G_SHIFT) & 0xFF) > 224
        && ((c >> IM_COL32_B_SHIFT) & 0xFF) > 224;
}

static ImU32 physical_color_to_ImU32(const std::string& hex)
{
    unsigned char rgba[4] = {};
    Slic3r::GUI::BitmapCache::parse_color4(hex, rgba);
    ColorRGBA col(float(rgba[0]) / 255.f, float(rgba[1]) / 255.f, float(rgba[2]) / 255.f, float(rgba[3]) / 255.f);
    return ImGuiWrapper::to_ImU32(col);
}

void GLGizmoMmuSegmentation::on_opening()
{
    if (get_extruders_colors().size() > GLGizmoMmuSegmentation::EXTRUDERS_LIMIT)
        show_notification_extruders_limit_exceeded();
}

void GLGizmoMmuSegmentation::on_shutdown()
{
    m_parent.use_slope(false);
    m_parent.toggle_model_objects_visibility(true);
}

std::string GLGizmoMmuSegmentation::on_get_name() const
{
    return _u8L("Color Painting");
}

bool GLGizmoMmuSegmentation::on_is_selectable() const
{
    return (wxGetApp().preset_bundle->printers.get_edited_preset().printer_technology() == ptFFF
            && /*wxGetApp().get_mode() != comSimple && */wxGetApp().filaments_cnt() > 1);
}

bool GLGizmoMmuSegmentation::on_is_activable() const
{
    const Selection& selection = m_parent.get_selection();
    return !selection.is_empty() && (selection.is_single_full_instance() || selection.is_any_volume()) && wxGetApp().filaments_cnt() > 1;
}

//BBS: use the global one in 3DScene.cpp
/*static std::vector<ColorRGBA> get_extruders_colors()
{
    unsigned char                     rgb_color[3] = {};
    std::vector<std::string>          colors       = Slic3r::GUI::wxGetApp().plater()->get_extruder_colors_from_plater_config();
    std::vector<ColorRGBA> colors_out(colors.size());
    for (const std::string &color : colors) {
        Slic3r::GUI::BitmapCache::parse_color(color, rgb_color);
        size_t color_idx      = &color - &colors.front();
        colors_out[color_idx] = {float(rgb_color[0]) / 255.f, float(rgb_color[1]) / 255.f, float(rgb_color[2]) / 255.f, 1.f};
    }

    return colors_out;
}*/

static std::vector<int> get_extruder_id_for_volumes(const ModelObject &model_object)
{
    std::vector<int> extruders_idx;
    extruders_idx.reserve(model_object.volumes.size());
    for (const ModelVolume *model_volume : model_object.volumes) {
        if (!model_volume->is_model_part())
            continue;

        extruders_idx.emplace_back(model_volume->extruder_id());
    }

    return extruders_idx;
}

static std::vector<unsigned int> get_display_filament_ids(size_t total_filaments)
{
    std::vector<unsigned int> ordered_filament_ids;
    if (wxGetApp().plater() != nullptr)
        ordered_filament_ids = wxGetApp().plater()->sidebar().get_ui_ordered_filament_ids();

    std::vector<unsigned int> sanitized_filament_ids;
    sanitized_filament_ids.reserve(total_filaments);
    std::vector<bool> used_filament_ids(total_filaments + 1, false);
    // Trolli Slicer: the in-between steps of painted gradients are not swatches of their own.
    if (PresetBundle *bundle = wxGetApp().preset_bundle) {
        const size_t num_physical = bundle->filament_presets.size();
        for (unsigned int filament_id = 1; filament_id <= total_filaments; ++filament_id)
            used_filament_ids[filament_id] = bundle->mixed_filaments.is_ladder(filament_id, num_physical);
    }
    for (const unsigned int filament_id : ordered_filament_ids) {
        if (filament_id == 0 || filament_id > total_filaments || used_filament_ids[filament_id])
            continue;
        used_filament_ids[filament_id] = true;
        sanitized_filament_ids.emplace_back(filament_id);
    }

    for (unsigned int filament_id = 1; filament_id <= total_filaments; ++filament_id) {
        if (!used_filament_ids[filament_id])
            sanitized_filament_ids.emplace_back(filament_id);
    }

    return sanitized_filament_ids;
}

void GLGizmoMmuSegmentation::init_extruders_data(const std::vector<ColorRGBA> &extruder_colors)
{
    const unsigned int old_selected_filament_id =
        m_selected_extruder_idx < m_display_filament_ids.size() ? m_display_filament_ids[m_selected_extruder_idx] :
        (m_selected_extruder_idx < m_extruders_colors.size() ? unsigned(m_selected_extruder_idx + 1) : 0);

    m_extruders_colors = extruder_colors;
    m_display_filament_ids = get_display_filament_ids(m_extruders_colors.size());

    m_selected_extruder_idx = 0;
    if (!m_display_filament_ids.empty()) {
        auto selected_it = std::find(m_display_filament_ids.begin(), m_display_filament_ids.end(), old_selected_filament_id);
        if (selected_it != m_display_filament_ids.end())
            m_selected_extruder_idx = size_t(std::distance(m_display_filament_ids.begin(), selected_it));
    }

    // keep remap table consistent with current extruder count
    m_extruder_remap.resize(m_display_filament_ids.size());
    for (size_t i = 0; i < m_extruder_remap.size(); ++i)
        m_extruder_remap[i] = i;

    // Build minimal display context for gradient rendering
    std::vector<std::string> physical_hex = wxGetApp().plater()->get_extruder_colors_from_plater_config(nullptr, false);
    // Only physical_colors is used for gradient rendering; other fields intentionally at defaults
    m_mixed_display_context = MixedFilamentDisplayContext{physical_hex.size(), std::move(physical_hex), {}, {}, false};
    sanitize_gradient_stops();
}

void GLGizmoMmuSegmentation::init_extruders_data()
{
    init_extruders_data(get_extruders_colors());
}

bool GLGizmoMmuSegmentation::on_init()
{
    // BBS
    m_shortcut_key = WXK_CONTROL_N;

    // FIXME: maybe should be using GUI::shortkey_ctrl_prefix() or equivalent?
    const wxString ctrl  = _L("Ctrl+");
    // FIXME: maybe should be using GUI::shortkey_alt_prefix() or equivalent?
    const wxString alt   = _L("Alt+");
    const wxString shift = _L("Shift+");

    m_desc["clipping_of_view_caption"] = alt + _L("Mouse wheel");
    m_desc["clipping_of_view"]     = _L("Section view");
    m_desc["reset_direction"]     = _L("Reset direction");
    m_desc["cursor_size_caption"]  = ctrl + _L("Mouse wheel");
    m_desc["cursor_size"]          = _L("Pen size");
    m_desc["cursor_type"]          = _L("Pen shape");

    m_desc["paint_caption"]        = _L("Left mouse button");
    m_desc["paint"]                = _L("Paint");
    m_desc["erase_caption"]        = shift + _L("Left mouse button");
    m_desc["erase"]                = _L("Erase");
    m_desc["shortcut_key_caption"] = _L("Key 1~9");
    m_desc["shortcut_key"]         = _L("Choose filament");
    m_desc["edge_detection"]       = _L("Edge detection");
    m_desc["gap_area_caption"]     = ctrl + _L("Mouse wheel");
    m_desc["gap_area"]             = _L("Gap area");
    m_desc["perform"]              = _L("Perform");

    m_desc["remove_all"]           = _L("Erase all painting");
    m_desc["circle"]               = _L("Circle");
    m_desc["sphere"]               = _L("Sphere");
    m_desc["pointer"]              = _L("Triangles");

    m_desc["filaments"]            = _L("Filaments");
    m_desc["tool_type"]            = _L("Tool type");
    m_desc["tool_brush"]           = _L("Brush");
    m_desc["tool_smart_fill"]      = _L("Smart fill");
    m_desc["tool_bucket_fill"]     = _L("Bucket fill");

    m_desc["smart_fill_angle_caption"] = ctrl + _L("Mouse wheel");
    m_desc["smart_fill_angle"]     = _L("Smart fill angle");

    m_desc["height_range_caption"] = ctrl + _L("Mouse wheel");
    m_desc["height_range"]         = _L("Height range");

    //add toggle wire frame hint
    m_desc["toggle_wireframe_caption"]        = alt + shift + _L("Enter");
    m_desc["toggle_wireframe"]                = _L("Toggle Wireframe");

    // Filament remapping descriptions
    m_desc["perform_remap"]                   = _L("Remap filaments");
    m_desc["remap"]                           = _L("Remap");
    m_desc["cancel_remap"]                    = _L("Cancel");

    init_extruders_data();

    return true;
}

GLGizmoMmuSegmentation::GLGizmoMmuSegmentation(GLCanvas3D& parent, const std::string& icon_filename, unsigned int sprite_id)
    : GLGizmoPainterBase(parent, icon_filename, sprite_id), m_current_tool(ImGui::CircleButtonIcon)
{
}

void GLGizmoMmuSegmentation::render_painter_gizmo()
{
    const Selection& selection = m_parent.get_selection();

    glsafe(::glEnable(GL_BLEND));
    glsafe(::glEnable(GL_DEPTH_TEST));

    render_triangles(selection);

    m_c->object_clipper()->render_cut();
    m_c->instances_hider()->render_cut();
    render_cursor();

    glsafe(::glDisable(GL_BLEND));
}

void GLGizmoMmuSegmentation::data_changed(bool is_serializing)
{
    GLGizmoPainterBase::data_changed(is_serializing);
    if (m_state != On || wxGetApp().preset_bundle->printers.get_edited_preset().printer_technology() != ptFFF || wxGetApp().extruders_edited_cnt() <= 1)
        return;

    ModelObject* model_object = m_c->selection_info()->model_object();
    const std::vector<ColorRGBA> current_extruder_colors = get_extruders_colors();
    const int prev_extruders_count = int(m_extruders_colors.size());
    const int current_extruders_count = int(current_extruder_colors.size());
    const std::vector<unsigned int> current_display_filament_ids = get_display_filament_ids(current_extruder_colors.size());
    if (prev_extruders_count != current_extruders_count) {
        if (current_extruder_colors.size() > GLGizmoMmuSegmentation::EXTRUDERS_LIMIT)
            show_notification_extruders_limit_exceeded();

        this->init_extruders_data(current_extruder_colors);
        // Reinitialize triangle selectors because of change of extruder count need also change the size of GLIndexedVertexArray
        if (prev_extruders_count != current_extruders_count)
            this->init_model_triangle_selectors();
    }
    else if (current_extruder_colors != m_extruders_colors) {
        this->init_extruders_data(current_extruder_colors);
        this->update_triangle_selectors_colors();
    }
    else if (current_display_filament_ids != m_display_filament_ids) {
        this->init_extruders_data(current_extruder_colors);
    }
    else if (model_object != nullptr && get_extruder_id_for_volumes(*model_object) != m_volumes_extruder_idxs) {
        this->init_model_triangle_selectors();
    }
}

// BBS
void GLGizmoMmuSegmentation::refresh_from_model()
{
    // Same reload pairing data_changed() uses on extruder-count changes, but
    // unconditional: palette/painting rewrites that keep the total count must also
    // re-deserialize the selector states, or the stale editing copy would keep
    // rendering the old mapping and its next update_model_object() would write
    // that stale copy back over the model.
    init_extruders_data();
    init_model_triangle_selectors();
}

bool GLGizmoMmuSegmentation::on_number_key_down(int number)
{
    int extruder_idx = number - 1;
    if (extruder_idx >= 0 && size_t(extruder_idx) < m_display_filament_ids.size()) {
        if (m_gradient_mode) {
            // a drag that is still going on continues as a new stroke in the chosen filament
            SplitPaintingStroke();
            m_gradient_mode = false;
        }
        m_selected_extruder_idx = extruder_idx;
    }

    return true;
}

bool GLGizmoMmuSegmentation::on_key_down_select_tool_type(int keyCode)
{
    wchar_t selectedTool = 0;
    switch (keyCode)
    {
    case 'F':
        selectedTool = ImGui::FillButtonIcon;
        break;
    case 'T':
        selectedTool = ImGui::TriangleButtonIcon;
        break;
    case 'S':
        selectedTool = ImGui::SphereButtonIcon;
        break;
    case 'C':
        selectedTool = ImGui::CircleButtonIcon;
        break;
    case 'H':
        selectedTool = ImGui::HeightRangeIcon;
        break;
    case 'G':
        selectedTool = ImGui::GapFillIcon;
        break;
    default:
        return false;
    }

    if (selectedTool != m_current_tool)
    {
        const wchar_t oldTool = m_current_tool;
        // Keep the drag painting with the new tool as a separate stroke.
        SplitPaintingStroke();
        m_current_tool = selectedTool;
        tool_changed(oldTool, m_current_tool);
    }
    return true;
}

static void render_extruders_combo(const std::string& label,
                                   const std::vector<std::string>& extruders,
                                   const std::vector<ColorRGBA>& extruders_colors,
                                   size_t& selection_idx)
{
    assert(!extruders_colors.empty());
    assert(extruders.size() == extruders_colors.size());

    size_t selection_out = selection_idx;
    // It is necessary to use BeginGroup(). Otherwise, when using SameLine() is called, then other items will be drawn inside the combobox.
    ImGui::BeginGroup();
    ImVec2 combo_pos = ImGui::GetCursorScreenPos();
    if (ImGui::BeginCombo(label.c_str(), "")) {
        for (size_t extruder_idx = 0; extruder_idx < extruders.size(); ++extruder_idx) {
            ImGui::PushID(int(extruder_idx));
            ImVec2 start_position = ImGui::GetCursorScreenPos();

            if (ImGui::Selectable("", extruder_idx == selection_idx))
                selection_out = extruder_idx;

            ImGui::SameLine();
            ImGuiStyle &style  = ImGui::GetStyle();
            float       height = ImGui::GetTextLineHeight();
            ImGui::GetWindowDrawList()->AddRectFilled(start_position, ImVec2(start_position.x + height + height / 2, start_position.y + height), ImGuiWrapper::to_ImU32(extruders_colors[extruder_idx]));
            ImGui::GetWindowDrawList()->AddRect(start_position, ImVec2(start_position.x + height + height / 2, start_position.y + height), IM_COL32_BLACK);

            ImGui::SetCursorScreenPos(ImVec2(start_position.x + height + height / 2 + style.FramePadding.x, start_position.y));
            ImGui::Text("%s", extruders[extruder_idx].c_str());
            ImGui::PopID();
        }

        ImGui::EndCombo();
    }

    ImVec2      backup_pos = ImGui::GetCursorScreenPos();
    ImGuiStyle &style      = ImGui::GetStyle();

    ImGui::SetCursorScreenPos(ImVec2(combo_pos.x + style.FramePadding.x, combo_pos.y + style.FramePadding.y));
    ImVec2 p      = ImGui::GetCursorScreenPos();
    float  height = ImGui::GetTextLineHeight();

    ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + height + height / 2, p.y + height), ImGuiWrapper::to_ImU32(extruders_colors[selection_idx]));
    ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + height + height / 2, p.y + height), IM_COL32_BLACK);

    ImGui::SetCursorScreenPos(ImVec2(p.x + height + height / 2 + style.FramePadding.x, p.y));
    ImGui::Text("%s", extruders[selection_out].c_str());
    ImGui::SetCursorScreenPos(backup_pos);
    ImGui::EndGroup();

    selection_idx = selection_out;
}

void GLGizmoMmuSegmentation::show_tooltip_information(float caption_max, float x, float y)
{
    ImTextureID normal_id = m_parent.get_gizmos_manager().get_icon_texture_id(GLGizmosManager::MENU_ICON_NAME::IC_TOOLBAR_TOOLTIP);
    ImTextureID hover_id  = m_parent.get_gizmos_manager().get_icon_texture_id(GLGizmosManager::MENU_ICON_NAME::IC_TOOLBAR_TOOLTIP_HOVER);

    caption_max += m_imgui->calc_text_size(std::string_view{": "}).x + 15.f;

    float  scale       = m_parent.get_scale();
    ImVec2 button_size = ImVec2(25 * scale, 25 * scale); // ORCA: Use exact resolution will prevent blur on icon
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {0, 0}); // ORCA: Dont add padding
    ImGui::ImageButton3(normal_id, hover_id, button_size);

    if (ImGui::IsItemHovered()) {
        ImGui::BeginTooltip2(ImVec2(x, y));
        auto draw_text_with_caption = [this, &caption_max](const wxString &caption, const wxString &text) {
            m_imgui->text_colored(ImGuiWrapper::COL_ACTIVE, caption);
            ImGui::SameLine(caption_max);
            m_imgui->text_colored(ImGuiWrapper::COL_WINDOW_BG, text);
        };

        std::vector<std::string> tip_items;
        switch (m_tool_type) {
            case ToolType::BRUSH: 
                tip_items = {"paint", "erase", "cursor_size", "clipping_of_view", "toggle_wireframe"};
                break;
            case ToolType::BUCKET_FILL: 
                tip_items = {"paint", "erase", "smart_fill_angle", "clipping_of_view", "toggle_wireframe"};
                break;
            case ToolType::SMART_FILL:
                // TODO:
                break;
            case ToolType::GAP_FILL:
                tip_items = {"gap_area", "toggle_wireframe"};
                break;
            default:
                break;
        }
        for (const auto &t : tip_items) draw_text_with_caption(m_desc.at(t + "_caption") + ": ", m_desc.at(t));
        ImGui::EndTooltip();
    }
    ImGui::PopStyleVar(2);
}

void GLGizmoMmuSegmentation::on_render_input_window(float x, float y, float bottom_limit)
{
    if (!m_c->selection_info()->model_object()) return;

    const float approx_height = m_imgui->scaled(!gradient_available() ? 22.0f : m_gradient_mode ? 38.0f : 24.0f);
    y = std::min(y, std::max(bottom_limit - approx_height, 0.f));
    GizmoImguiSetNextWIndowPos(x, y, ImGuiCond_Always);

    wchar_t old_tool = m_current_tool;

    // BBS
    ImGuiWrapper::push_toolbar_style(m_parent.get_scale());
    GizmoImguiBegin(get_name(), ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

    // First calculate width of all the texts that are could possibly be shown. We will decide set the dialog width based on that:
    const float space_size = m_imgui->get_style_scaling() * 8;
    const float clipping_slider_left  = std::max(m_imgui->calc_text_size(m_desc.at("clipping_of_view")).x + m_imgui->scaled(1.5f),
        m_imgui->calc_text_size(m_desc.at("reset_direction")).x + m_imgui->scaled(1.5f) + ImGui::GetStyle().FramePadding.x * 2);
    const float cursor_slider_left = m_imgui->calc_text_size(m_desc.at("cursor_size")).x + m_imgui->scaled(1.5f);
    const float smart_fill_slider_left = m_imgui->calc_text_size(m_desc.at("smart_fill_angle")).x + m_imgui->scaled(1.5f);
    const float edge_detect_slider_left = m_imgui->calc_text_size(m_desc.at("edge_detection")).x + m_imgui->scaled(1.f);
    const float gap_area_slider_left = m_imgui->calc_text_size(m_desc.at("gap_area")).x + m_imgui->scaled(1.5f) + space_size;
    const float height_range_slider_left = m_imgui->calc_text_size(m_desc.at("height_range")).x + m_imgui->scaled(2.f);

    const float remove_btn_width = m_imgui->calc_text_size(m_desc.at("remove_all")).x + m_imgui->scaled(1.f);
    const float filter_btn_width = m_imgui->calc_text_size(m_desc.at("perform")).x + m_imgui->scaled(1.f);
    const float remap_btn_width = m_imgui->calc_text_size(m_desc.at("perform_remap")).x + m_imgui->scaled(1.f);
    const float buttons_width = remove_btn_width + filter_btn_width + remap_btn_width + m_imgui->scaled(2.f);
    const float minimal_slider_width = m_imgui->scaled(4.f);
    const float color_button_width = m_imgui->calc_text_size(std::string_view{""}).x + m_imgui->scaled(1.75f);
    const size_t total_filament_count = m_extruders_colors.size();
    const std::string max_filament_label = std::to_string(std::max<size_t>(total_filament_count, 1));
    const ImVec2 max_filament_label_size = ImGui::CalcTextSize(max_filament_label.c_str(), NULL, true);

    float caption_max = 0.f;
    float total_text_max = 0.f;
    for (const auto &t : std::array<std::string, 6>{"paint", "erase", "cursor_size", "smart_fill_angle", "height_range", "clipping_of_view"}) {
        caption_max = std::max(caption_max, m_imgui->calc_text_size(m_desc[t + "_caption"]).x);
        total_text_max = std::max(total_text_max, m_imgui->calc_text_size(m_desc[t]).x);
    }
    total_text_max += caption_max + m_imgui->scaled(1.f);
    caption_max += m_imgui->scaled(1.f);

    const float circle_max_width = std::max(clipping_slider_left,cursor_slider_left);
    const float height_max_width = std::max(clipping_slider_left,height_range_slider_left);
    const float sliders_left_width = std::max(smart_fill_slider_left,
                                         std::max(cursor_slider_left, std::max(edge_detect_slider_left, std::max(gap_area_slider_left, std::max(height_range_slider_left,
                                                                                                                                              clipping_slider_left))))) + space_size;
    const float slider_icon_width = m_imgui->get_slider_icon_size().x;
    float window_width = minimal_slider_width + sliders_left_width + slider_icon_width;
    const int max_filament_items_per_line = 8;
    const float empty_button_width = m_imgui->calc_button_size("").x;
    const float filament_item_width = std::max(empty_button_width, max_filament_label_size.x + m_imgui->scaled(1.4f)) + m_imgui->scaled(1.5f);

    window_width = std::max(window_width, total_text_max);
    window_width = std::max(window_width, buttons_width);
    window_width = std::max(window_width, max_filament_items_per_line * filament_item_width + +m_imgui->scaled(0.5f));

    const float sliders_width = m_imgui->scaled(7.0f);
    const float drag_left_width = ImGui::GetStyle().WindowPadding.x + sliders_width - space_size;

    const float max_tooltip_width = ImGui::GetFontSize() * 20.0f;
    ImDrawList * draw_list = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    static float color_button_high  = 25.0;
    draw_list->AddRectFilled({pos.x - 10.0f, pos.y - 7.0f}, {pos.x + window_width + ImGui::GetFrameHeight(), pos.y + color_button_high}, ImGui::GetColorU32(ImGuiCol_FrameBgActive, 1.0f), 5.0f);

    float color_button = ImGui::GetCursorPos().y;

    m_imgui->text(m_desc.at("filaments"));

    float start_pos_x = ImGui::GetCursorPos().x;
    size_t n_extruder_colors = std::min(GLGizmoMmuSegmentation::EXTRUDERS_LIMIT, m_display_filament_ids.size());
    for (size_t extruder_idx = 0; extruder_idx < n_extruder_colors; ++extruder_idx) {
        const unsigned int actual_filament_id = m_display_filament_ids[extruder_idx];
        if (actual_filament_id == 0 || actual_filament_id > m_extruders_colors.size())
            continue;
        const ColorRGBA &extruder_color = m_extruders_colors[actual_filament_id - 1];
        ImVec4           color_vec      = ImGuiWrapper::to_ImVec4(extruder_color);
        std::string color_label = std::string("##extruder color ") + std::to_string(extruder_idx);
        std::string item_text = std::to_string(extruder_idx + 1);
        const ImVec2 label_size = ImGui::CalcTextSize(item_text.c_str(), NULL, true);

        const ImVec2 button_size(max_filament_label_size.x + m_imgui->scaled(0.5f), 0.f);

        // --- Gradient eligibility check ---
        const MixedFilament* mf_data = nullptr;
        if (const auto* pb = wxGetApp().preset_bundle) {
            size_t num_phys = static_cast<size_t>(std::max(wxGetApp().filaments_cnt(), 0));
            mf_data = pb->mixed_filaments.mixed_filament_from_id(actual_filament_id, num_phys);
        }
        const bool is_gradient = mf_data && is_simple_gradient(*mf_data);

        float button_offset = start_pos_x;
        if (extruder_idx % max_filament_items_per_line != 0) {
            button_offset += filament_item_width * (extruder_idx % max_filament_items_per_line);
            ImGui::SameLine(button_offset);
        }

        if (is_gradient) {
            // --- Gradient path: ColorButton for sizing + interaction, then draw gradient on top ---
            // Resolve gradient endpoint colors first
            ImU32 phys_a = IM_COL32(0x26, 0xA6, 0x9A, 255);
            ImU32 phys_b = IM_COL32(0x26, 0xA6, 0x9A, 255);
            if (mf_data->component_a > 0 && mf_data->component_a <= m_mixed_display_context.physical_colors.size())
                phys_a = physical_color_to_ImU32(m_mixed_display_context.physical_colors[mf_data->component_a - 1]);
            if (mf_data->component_b > 0 && mf_data->component_b <= m_mixed_display_context.physical_colors.size())
                phys_b = physical_color_to_ImU32(m_mixed_display_context.physical_colors[mf_data->component_b - 1]);
            bool a_to_b = mf_data->gradient_start >= mf_data->gradient_end;
            ImU32 bottom_col = a_to_b ? phys_a : phys_b;
            ImU32 top_col    = a_to_b ? phys_b : phys_a;

            // Average color for ColorButton's solid fill (hidden by gradient overlay)
            int avg_r = int((((bottom_col >> IM_COL32_R_SHIFT) & 0xFF) + ((top_col >> IM_COL32_R_SHIFT) & 0xFF)) / 2);
            int avg_g = int((((bottom_col >> IM_COL32_G_SHIFT) & 0xFF) + ((top_col >> IM_COL32_G_SHIFT) & 0xFF)) / 2);
            int avg_b = int((((bottom_col >> IM_COL32_B_SHIFT) & 0xFF) + ((top_col >> IM_COL32_B_SHIFT) & 0xFF)) / 2);
            ImVec4 avg_color_vec(float(avg_r) / 255.f, float(avg_g) / 255.f, float(avg_b) / 255.f, 1.f);

            // ColorButton provides exact sizing, click detection, border, and cursor advance
            ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_NoTooltip;
            if (m_selected_extruder_idx != extruder_idx || gradient_active()) flags |= ImGuiColorEditFlags_NoBorder;
            #ifdef __APPLE__
                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGuiWrapper::COL_ORCA);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0);
                bool color_picked = ImGui::ColorButton(color_label.c_str(), avg_color_vec, flags, button_size);
                ImGui::PopStyleVar(2);
                ImGui::PopStyleColor(1);
            #else
                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGuiWrapper::COL_ORCA);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2.0);
                bool color_picked = ImGui::ColorButton(color_label.c_str(), avg_color_vec, flags, button_size);
                ImGui::PopStyleVar(2);
                ImGui::PopStyleColor(1);
            #endif
            color_button_high = ImGui::GetCursorPos().y - color_button - 2.0;
            if (color_picked) { select_swatch(extruder_idx); }

            // Draw gradient slightly inset to match solid color block visual size
            ImVec2 btn_min = ImGui::GetItemRectMin();
            ImVec2 btn_max = ImGui::GetItemRectMax();
            const float inset = 2.5f;
            ImVec2 fill_min(btn_min.x + inset, btn_min.y + inset);
            ImVec2 fill_max(btn_max.x - inset, btn_max.y - inset);
            float fill_h = fill_max.y - fill_min.y;

            // Per-scanline gradient fill (pos=0 bottom, pos=1 top)
            if (fill_h > 0.0f) {
                for (int y_i = 0; y_i < int(std::round(fill_h)); ++y_i) {
                    double pos = 1.0 - double(y_i) / double(fill_h);
                    ImU32 c = interpolate_ImU32(bottom_col, top_col, pos);
                    draw_list->AddRectFilled(
                        ImVec2(fill_min.x, fill_min.y + float(y_i)),
                        ImVec2(fill_max.x, fill_min.y + float(y_i + 1)), c);
                }
            }

            // Very-light gradient border
            if (very_light(bottom_col) && very_light(top_col))
                draw_list->AddRect(fill_min, fill_max, IM_COL32(128, 128, 128, 255), ImGui::GetStyle().FrameRounding, 0, 1.0f);

            // Tooltip
            if (ImGui::IsItemHovered()) {
                if (extruder_idx < 9)
                    m_imgui->tooltip(_L("Shortcut Key ") + std::to_string(extruder_idx + 1), max_tooltip_width);
                else
                    m_imgui->tooltip(wxString::Format(_L("Filament %d"), int(extruder_idx + 1)), max_tooltip_width);
            }

            // Number text centered on button
            float lum_avg = (bT601_luminance(bottom_col) + bT601_luminance(top_col)) * 0.5f;
            ImU32 text_col = (lum_avg < 0.51f) ? IM_COL32(255, 255, 255, 255) : IM_COL32(0, 0, 0, 255);
            float text_w = ImGui::CalcTextSize(item_text.c_str()).x;
            draw_list->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                ImVec2(btn_min.x + (btn_max.x - btn_min.x - text_w) / 2.f,
                       btn_min.y + (btn_max.y - btn_min.y - ImGui::GetFontSize()) / 2.f),
                text_col, item_text.c_str());

        } else {
        // draw filament background
        ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_NoTooltip;
        if (m_selected_extruder_idx != extruder_idx || gradient_active()) flags |= ImGuiColorEditFlags_NoBorder;
        #ifdef __APPLE__
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGuiWrapper::COL_ORCA); // ORCA use orca color for selected filament border
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0);
            bool color_picked = ImGui::ColorButton(color_label.c_str(), color_vec, flags, button_size);
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(1);
        #else
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGuiWrapper::COL_ORCA); // ORCA use orca color for selected filament border
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2.0);
            bool color_picked = ImGui::ColorButton(color_label.c_str(), color_vec, flags, button_size);
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(1);
        #endif
        color_button_high = ImGui::GetCursorPos().y - color_button - 2.0;
        if (color_picked) { select_swatch(extruder_idx); }

        if (ImGui::IsItemHovered()) {
            if (extruder_idx < 9)
                m_imgui->tooltip(_L("Shortcut Key ") + std::to_string(extruder_idx + 1), max_tooltip_width);
            else
                m_imgui->tooltip(wxString::Format(_L("Filament %d"), int(extruder_idx + 1)), max_tooltip_width);
        }

        // draw filament id
        float gray = 0.299 * extruder_color.r() + 0.587 * extruder_color.g() + 0.114 * extruder_color.b();
        ImGui::SameLine(button_offset + (button_size.x - label_size.x) / 2.f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {10.0,15.0});
        if (gray * 255.f < 80.f)
            ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", item_text.c_str());
        else
            ImGui::TextColored(ImVec4(0.0f, 0.0f, 0.0f, 1.0f), "%s", item_text.c_str());

        ImGui::PopStyleVar();
        }
    }
    //ImGui::NewLine();
    ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1));

    if (n_extruder_colors > 0) {
        int selected_filament = int(m_selected_extruder_idx) + 1;
        ImGui::AlignTextToFramePadding();
        m_imgui->text(_L("Selected filament"));
        ImGui::SameLine();
        ImGui::PushItemWidth(m_imgui->scaled(4.5f));
        if (ImGui::InputInt("##selected_filament", &selected_filament, 1, 10, ImGuiInputTextFlags_CharsDecimal)) {
            selected_filament = std::clamp(selected_filament, 1, int(n_extruder_colors));
            select_swatch(size_t(selected_filament - 1));
        }
        ImGui::SameLine();
        m_imgui->text(wxString::Format(_L("/ %d"), int(n_extruder_colors)));
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1));

        // Gradient mixed filament: say which way it runs and where it starts and ends (the same two lines are drawn on the model).
        if (m_selected_extruder_idx < m_display_filament_ids.size() && m_c->selection_info() != nullptr && m_c->selection_info()->model_object() != nullptr) {
            const std::vector<GradientPreview::Slot> gradient_slots = GradientPreview::build_slots(m_extruders_colors);
            const int gradient_slot = GradientPreview::slot_of_state(gradient_slots, m_display_filament_ids[m_selected_extruder_idx]);
            if (gradient_slot > 0) {
                const GradientPreview::Slot& slot = gradient_slots[size_t(gradient_slot) - 1];
                const std::vector<GradientPreview::Range> ranges =
                    GradientPreview::object_ranges(*m_c->selection_info()->model_object(), m_parent.get_selection().get_instance_idx(), gradient_slots);
                const unsigned int bottom = slot.start >= slot.end ? slot.component_a : slot.component_b;
                const unsigned int top    = slot.start >= slot.end ? slot.component_b : slot.component_a;
                if (ranges[size_t(gradient_slot) - 1].valid())
                    m_imgui->text_wrapped(wxString::Format(_L("Gradient: filament %d at the bottom, filament %d at the top, between the two marked lines "
                                                              "(height %.2f to %.2f mm of the painted area)."),
                                                           int(bottom), int(top), ranges[size_t(gradient_slot) - 1].lo, ranges[size_t(gradient_slot) - 1].hi),
                                          window_width);
                else
                    m_imgui->text_wrapped(wxString::Format(_L("Gradient: filament %d at the bottom, filament %d at the top. Paint this filament to see "
                                                              "where it starts and ends."),
                                                           int(bottom), int(top)),
                                          window_width);
                ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1));
            }
        }
    }

    render_gradient_ui(window_width, max_tooltip_width);

    m_imgui->text(m_desc.at("tool_type"));

    std::array<wchar_t, 6> tool_ids;
    tool_ids = { ImGui::CircleButtonIcon, ImGui::SphereButtonIcon, ImGui::TriangleButtonIcon, ImGui::HeightRangeIcon, ImGui::FillButtonIcon, ImGui::GapFillIcon };
    std::array<wchar_t, 6> icons;
    if (m_is_dark_mode)
        icons = { ImGui::CircleButtonDarkIcon, ImGui::SphereButtonDarkIcon, ImGui::TriangleButtonDarkIcon, ImGui::HeightRangeDarkIcon, ImGui::FillButtonDarkIcon, ImGui::GapFillDarkIcon };
    else
        icons = { ImGui::CircleButtonIcon, ImGui::SphereButtonIcon, ImGui::TriangleButtonIcon, ImGui::HeightRangeIcon, ImGui::FillButtonIcon, ImGui::GapFillIcon };
    std::array<wxString, 6> tool_tips = { _L("Circle"), _L("Sphere"), _L("Triangle"), _L("Height Range"), _L("Fill"), _L("Gap Fill") };
    for (int i = 0; i < tool_ids.size(); i++) {
        std::string  str_label = std::string("");
        std::wstring btn_name  = icons[i] + boost::nowide::widen(str_label);

        if (i != 0) ImGui::SameLine((empty_button_width + m_imgui->scaled(1.75f)) * i + m_imgui->scaled(1.5f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.f, 0.f, 0.f, 0.f));                     // ORCA Removes button background on dark mode
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 1.f, 1.f, 1.f));                       // ORCA Fixes icon rendered without colors while using Light theme
        if (m_current_tool == tool_ids[i]) {
            ImGui::PushStyleColor(ImGuiCol_Button,          ImVec4(0.f, 0.59f, 0.53f, 0.25f));  // ORCA use orca color for selected tool / brush
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,   ImVec4(0.f, 0.59f, 0.53f, 0.25f));  // ORCA use orca color for selected tool / brush
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,    ImVec4(0.f, 0.59f, 0.53f, 0.30f));  // ORCA use orca color for selected tool / brush
            ImGui::PushStyleColor(ImGuiCol_Border,          ImGuiWrapper::COL_ORCA);            // ORCA use orca color for border on selected tool / brush
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 1.0);
        }
        bool btn_clicked = ImGui::Button(into_u8(btn_name).c_str());
        if (m_current_tool == tool_ids[i])
        {
            ImGui::PopStyleColor(4);
            ImGui::PopStyleVar(2);
        }
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(1);

        if (btn_clicked && m_current_tool != tool_ids[i]) {
            FinishPaintingInteraction();
            m_current_tool = tool_ids[i];
        }

        if (ImGui::IsItemHovered()) {
            m_imgui->tooltip(tool_tips[i], max_tooltip_width);
        }
    }

    ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1));

    if (m_current_tool != old_tool)
        this->tool_changed(old_tool, m_current_tool);

    if (m_current_tool == ImGui::CircleButtonIcon || m_current_tool == ImGui::SphereButtonIcon) {
        if (m_current_tool == ImGui::CircleButtonIcon)
            m_cursor_type = TriangleSelector::CursorType::CIRCLE;
        else
             m_cursor_type = TriangleSelector::CursorType::SPHERE;
        m_tool_type = ToolType::BRUSH;

        ImGui::AlignTextToFramePadding();
        m_imgui->text(m_desc.at("cursor_size"));
        ImGui::SameLine(circle_max_width);
        ImGui::PushItemWidth(sliders_width);
        m_imgui->bbl_slider_float_style("##cursor_radius", &m_cursor_radius, CursorRadiusMin, CursorRadiusMax, "%.2f", 1.0f, true);
        ImGui::SameLine(drag_left_width + circle_max_width);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        ImGui::BBLDragFloat("##cursor_radius_input", &m_cursor_radius, 0.05f, 0.0f, 0.0f, "%.2f");

        ImGui::Separator();
        if (m_c->object_clipper()->get_position() == 0.f) {
            ImGui::AlignTextToFramePadding();
            m_imgui->text(m_desc.at("clipping_of_view"));
        }
        else {
            if (m_imgui->button(m_desc.at("reset_direction"))) {
                wxGetApp().CallAfter([this]() {
                    m_c->object_clipper()->set_position_by_ratio(-1., false);
                    });
            }
        }

        auto clp_dist = float(m_c->object_clipper()->get_position());
        ImGui::SameLine(circle_max_width);
        ImGui::PushItemWidth(sliders_width);
        bool slider_clp_dist = m_imgui->bbl_slider_float_style("##clp_dist", &clp_dist, 0.f, 1.f, "%.2f", 1.0f, true);
        ImGui::SameLine(drag_left_width + circle_max_width);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        bool b_clp_dist_input = ImGui::BBLDragFloat("##clp_dist_input", &clp_dist, 0.05f, 0.0f, 0.0f, "%.2f");

        if (slider_clp_dist || b_clp_dist_input) { m_c->object_clipper()->set_position_by_ratio(clp_dist, true); }

    } else if (m_current_tool == ImGui::TriangleButtonIcon) {
        m_cursor_type = TriangleSelector::CursorType::POINTER;
        m_tool_type   = ToolType::BRUSH;

        if (m_c->object_clipper()->get_position() == 0.f) {
            ImGui::AlignTextToFramePadding();
            m_imgui->text(m_desc.at("clipping_of_view"));
        }
        else {
            if (m_imgui->button(m_desc.at("reset_direction"))) {
                wxGetApp().CallAfter([this]() {
                    m_c->object_clipper()->set_position_by_ratio(-1., false);
                    });
            }
        }

        auto clp_dist = float(m_c->object_clipper()->get_position());
        ImGui::SameLine(clipping_slider_left);
        ImGui::PushItemWidth(sliders_width);
        bool slider_clp_dist = m_imgui->bbl_slider_float_style("##clp_dist", &clp_dist, 0.f, 1.f, "%.2f", 1.0f, true);
        ImGui::SameLine(drag_left_width + clipping_slider_left);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        bool b_clp_dist_input = ImGui::BBLDragFloat("##clp_dist_input", &clp_dist, 0.05f, 0.0f, 0.0f, "%.2f");

        if (slider_clp_dist || b_clp_dist_input) { m_c->object_clipper()->set_position_by_ratio(clp_dist, true); }

    } else if (m_current_tool == ImGui::FillButtonIcon) {
        m_cursor_type = TriangleSelector::CursorType::POINTER;
        if (m_imgui->bbl_checkbox(m_desc["edge_detection"], m_detect_geometry_edge))
            FinishPaintingInteraction();
        m_tool_type = ToolType::BUCKET_FILL;

        if (m_detect_geometry_edge) {
            ImGui::AlignTextToFramePadding();
            m_imgui->text(m_desc["smart_fill_angle"]);
            std::string format_str = std::string("%.f") + I18N::translate_utf8("°", "Face angle threshold,"
                                                                                    "placed after the number with no whitespace in between.");
            ImGui::SameLine(sliders_left_width);
            ImGui::PushItemWidth(sliders_width);
            if (m_imgui->bbl_slider_float_style("##smart_fill_angle", &m_smart_fill_angle, SmartFillAngleMin, SmartFillAngleMax, format_str.data(), 1.0f, true))
                FinishPaintingInteraction();
            ImGui::SameLine(drag_left_width + sliders_left_width);
            ImGui::PushItemWidth(1.5 * slider_icon_width);
            if (ImGui::BBLDragFloat("##smart_fill_angle_input", &m_smart_fill_angle, 0.05f, 0.0f, 0.0f, "%.2f"))
                FinishPaintingInteraction();
        } else {
            // set to negative value to disable edge detection
            m_smart_fill_angle = -1.f;
        }
        ImGui::Separator();
        if (m_c->object_clipper()->get_position() == 0.f) {
            ImGui::AlignTextToFramePadding();
            m_imgui->text(m_desc.at("clipping_of_view"));
        }
        else {
            if (m_imgui->button(m_desc.at("reset_direction"))) {
                wxGetApp().CallAfter([this]() {
                    m_c->object_clipper()->set_position_by_ratio(-1., false);
                    });
            }
        }

        auto clp_dist = float(m_c->object_clipper()->get_position());
        ImGui::SameLine(sliders_left_width);
        ImGui::PushItemWidth(sliders_width);
        bool slider_clp_dist = m_imgui->bbl_slider_float_style("##clp_dist", &clp_dist, 0.f, 1.f, "%.2f", 1.0f, true);
        ImGui::SameLine(drag_left_width + sliders_left_width);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        bool b_clp_dist_input = ImGui::BBLDragFloat("##clp_dist_input", &clp_dist, 0.05f, 0.0f, 0.0f, "%.2f");

        if (slider_clp_dist || b_clp_dist_input) { m_c->object_clipper()->set_position_by_ratio(clp_dist, true);}

    } else if (m_current_tool == ImGui::HeightRangeIcon) {
        m_tool_type   = ToolType::BRUSH;
        m_cursor_type = TriangleSelector::CursorType::HEIGHT_RANGE;
        ImGui::AlignTextToFramePadding();
        m_imgui->text(m_desc["height_range"] + ":");
        ImGui::SameLine(height_max_width);
        ImGui::PushItemWidth(sliders_width);
        std::string format_str = std::string("%.2f") + I18N::translate_utf8("mm", "Heigh range," "Facet in [cursor z, cursor z + height] will be selected.");
        m_imgui->bbl_slider_float_style("##cursor_height", &m_cursor_height, CursorHeightMin, CursorHeightMax, format_str.data(), 1.0f, true);
        ImGui::SameLine(drag_left_width + height_max_width);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        ImGui::BBLDragFloat("##cursor_height_input", &m_cursor_height, 0.05f, 0.0f, 0.0f, "%.2f");

        ImGui::Separator();
        if (m_c->object_clipper()->get_position() == 0.f) {
            ImGui::AlignTextToFramePadding();
            m_imgui->text(m_desc.at("clipping_of_view"));
        }
        else {
            if (m_imgui->button(m_desc.at("reset_direction"))) {
                wxGetApp().CallAfter([this]() {
                    m_c->object_clipper()->set_position_by_ratio(-1., false);
                    });
            }
        }

        auto clp_dist = float(m_c->object_clipper()->get_position());
        ImGui::SameLine(height_max_width);
        ImGui::PushItemWidth(sliders_width);
        bool slider_clp_dist = m_imgui->bbl_slider_float_style("##clp_dist", &clp_dist, 0.f, 1.f, "%.2f", 1.0f, true);
        ImGui::SameLine(drag_left_width + height_max_width);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        bool b_clp_dist_input = ImGui::BBLDragFloat("##clp_dist_input", &clp_dist, 0.05f, 0.0f, 0.0f, "%.2f");

        if (slider_clp_dist || b_clp_dist_input) { m_c->object_clipper()->set_position_by_ratio(clp_dist, true); }
    }
    else if (m_current_tool == ImGui::GapFillIcon) {
        m_tool_type = ToolType::GAP_FILL;
        m_cursor_type = TriangleSelector::CursorType::POINTER;
        ImGui::AlignTextToFramePadding();
        m_imgui->text(m_desc["gap_area"] + ":");
        ImGui::SameLine(gap_area_slider_left);
        ImGui::PushItemWidth(sliders_width);
        std::string format_str = std::string("%.2f") + I18N::translate_utf8("", "Triangle patch area threshold,""triangle patch will be merged to neighbor if its area is less than threshold");
        m_imgui->bbl_slider_float_style("##gap_area", &TriangleSelectorPatch::gap_area, TriangleSelectorPatch::GapAreaMin, TriangleSelectorPatch::GapAreaMax, format_str.data(), 1.0f, true);
        ImGui::SameLine(drag_left_width + gap_area_slider_left);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        ImGui::BBLDragFloat("##gap_area_input", &TriangleSelectorPatch::gap_area, 0.05f, 0.0f, 0.0f, "%.2f");
    }

    ImGui::Separator();
    if(m_imgui->bbl_checkbox(_L("Vertical"), m_vertical_only)){
        if(m_vertical_only){
            m_horizontal_only = false;
        }
    }
    if(m_imgui->bbl_checkbox(_L("Horizontal"), m_horizontal_only)){
        if(m_horizontal_only){
            m_vertical_only = false;
        }
    }

    ImGui::Separator();


    if (m_imgui->button(m_desc.at("perform_remap"))) {
        m_show_filament_remap_ui = !m_show_filament_remap_ui;
        if (m_show_filament_remap_ui) {
            // reset remap to identity on opening
            m_extruder_remap.resize(m_extruders_colors.size());
            for (size_t i = 0; i < m_extruder_remap.size(); ++i)
                m_extruder_remap[i] = i;
        }
    }
    
    // Render filament swap UI if enabled
    if (m_show_filament_remap_ui) {
        ImGui::Separator();
        render_filament_remap_ui(window_width, max_tooltip_width);
    }
    ImGui::Separator();

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, 10.0f));
    float get_cur_y = ImGui::GetContentRegionMax().y + ImGui::GetFrameHeight() + y;
    show_tooltip_information(caption_max, x, get_cur_y);

    float f_scale =m_parent.get_gizmos_manager().get_layout_scale();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f * f_scale));

    ImGui::SameLine();

    if (m_current_tool == ImGui::GapFillIcon) {
        if (m_imgui->button(m_desc.at("perform"))) {
            Plater::TakeSnapshot snapshot(wxGetApp().plater(), "Gap fill", UndoRedo::SnapshotType::GizmoAction);

            for (int i = 0; i < m_triangle_selectors.size(); i++) {
                TriangleSelectorPatch* ts_mm = dynamic_cast<TriangleSelectorPatch*>(m_triangle_selectors[i].get());
                if (!ts_mm) continue;
                ts_mm->update_selector_triangles();
                ts_mm->request_update_render_data(true);
            }
            update_model_object();
            m_parent.set_as_dirty();
        }

        ImGui::SameLine();
    }

    if (m_imgui->button(m_desc.at("remove_all"))) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), "Reset selection", UndoRedo::SnapshotType::GizmoAction);
        ModelObject *        mo  = m_c->selection_info()->model_object();
        int                  idx = -1;
        for (ModelVolume *mv : mo->volumes)
            if (mv->is_model_part()) {
                ++idx;
                m_triangle_selectors[idx]->reset();
                m_triangle_selectors[idx]->request_update_render_data(true);
            }

        update_model_object();
        m_parent.set_as_dirty();
    }
    ImGui::PopStyleVar(2);
    GizmoImguiEnd();

    // BBS
    ImGuiWrapper::pop_toolbar_style();
}

// --- Trolli Slicer: gradient brush ---

bool GLGizmoMmuSegmentation::gizmo_event(SLAGizmoEventType action, const Vec2d& mouse_position, bool shift_down, bool alt_down, bool control_down)
{
    if (!shift_down && (action == SLAGizmoEventType::LeftDown || action == SLAGizmoEventType::Dragging) && gradient_active() && !gradient_ready()) {
        // Nothing to paint with yet. A click is passed on, so that it moves the camera like a click beside the model.
        if (action == SLAGizmoEventType::LeftDown)
            return false;
        if (m_button_down == Button::Left)
            return true;
    }
    return GLGizmoPainterBase::gizmo_event(action, mouse_position, shift_down, alt_down, control_down);
}

GradientBake::Ramp GLGizmoMmuSegmentation::gradient_ramp() const
{
    GradientBake::Ramp ramp;
    ramp.stops     = m_gradient_stops;
    ramp.period_mm = m_gradient_repeat ? double(m_gradient_period) : 0.;
    return ramp;
}

bool GLGizmoMmuSegmentation::gradient_available() const
{
    // up in the assembly view is not up on the print bed
    return m_parent.get_canvas_type() != GLCanvas3D::CanvasAssembleView && m_mixed_display_context.num_physical >= 2;
}

bool GLGizmoMmuSegmentation::gradient_rows_exist() const
{
    const PresetBundle *bundle = wxGetApp().preset_bundle;
    if (bundle == nullptr)
        return false;
    std::vector<std::array<unsigned int, GradientBake::STEPS - 1>> ids;
    return bundle->mixed_filaments.find_ladder_rows(GradientBake::ladder_pairs(gradient_ramp()), bundle->filament_presets.size(), ids);
}

bool GLGizmoMmuSegmentation::gradient_ready() const
{
    if (!gradient_active() || !gradient_ramp().valid())
        return false;
    const PresetBundle *bundle = wxGetApp().preset_bundle;
    if (bundle == nullptr)
        return false;
    // The marker is one above the last filament this gizmo knows, so its filament list has to be up to date.
    const size_t num_physical = bundle->filament_presets.size();
    if (num_physical != m_mixed_display_context.num_physical || bundle->mixed_filaments.total_filaments(num_physical) != m_extruders_colors.size() ||
        m_extruders_colors.size() >= EXTRUDERS_LIMIT)
        return false;
    return gradient_rows_exist();
}

ColorRGBA GLGizmoMmuSegmentation::gradient_marker_color() const
{
    float  r = 0.f, g = 0.f, b = 0.f;
    size_t count = 0;
    for (const unsigned int id : m_gradient_stops)
        if (id >= 1 && id <= m_extruders_colors.size()) {
            const ColorRGBA &color = m_extruders_colors[id - 1];
            r += color.r();
            g += color.g();
            b += color.b();
            ++count;
        }
    if (count == 0)
        return ColorRGBA(0.5f, 0.5f, 0.5f, 1.f);
    return ColorRGBA(r / float(count), g / float(count), b / float(count), 1.f);
}

// Colours by painted state: the volume's own filament, all filaments, the gradient marker.
std::vector<ColorRGBA> GLGizmoMmuSegmentation::build_ebt_colors(int volume_extruder_id) const
{
    std::vector<ColorRGBA> ebt_colors;
    if (m_extruders_colors.empty())
        return ebt_colors;
    const int extruder_idx = std::min(std::max(volume_extruder_id - 1, 0), int(m_extruders_colors.size()) - 1);
    ebt_colors.reserve(m_extruders_colors.size() + 2);
    ebt_colors.push_back(m_extruders_colors[size_t(extruder_idx)]);
    ebt_colors.insert(ebt_colors.end(), m_extruders_colors.begin(), m_extruders_colors.end());
    ebt_colors.push_back(gradient_marker_color());
    return ebt_colors;
}

void GLGizmoMmuSegmentation::sanitize_gradient_stops()
{
    const size_t num_physical = std::min(m_mixed_display_context.num_physical, m_extruders_colors.size());
    m_gradient_stops.erase(std::remove_if(m_gradient_stops.begin(), m_gradient_stops.end(),
                                          [num_physical](unsigned int id) { return id < 1 || id > num_physical; }),
                           m_gradient_stops.end());
    m_gradient_stops.erase(std::unique(m_gradient_stops.begin(), m_gradient_stops.end()), m_gradient_stops.end());
}

void GLGizmoMmuSegmentation::gradient_stops_changed()
{
    m_gradient_rows_failed = false;
    update_triangle_selectors_colors();
    m_parent.set_as_dirty();
}

void GLGizmoMmuSegmentation::select_swatch(size_t extruder_idx)
{
    if (m_gradient_mode) {
        FinishPaintingInteraction();
        m_gradient_mode = false;
    }
    m_selected_extruder_idx = extruder_idx;
}

// Adds the mixed filaments of the current ramp. Rebuilds sidebar controls, so never call it while ImGui renders.
void GLGizmoMmuSegmentation::create_gradient_rows()
{
    m_gradient_rows_pending = false;
    PresetBundle *bundle = wxGetApp().preset_bundle;
    if (get_state() != On || !gradient_active() || bundle == nullptr || m_c->selection_info() == nullptr || m_c->selection_info()->model_object() == nullptr)
        return;
    const GradientBake::Ramp ramp = gradient_ramp();
    if (!ramp.valid())
        return;

    FinishPaintingInteraction();

    Plater *plater = wxGetApp().plater();
    // physical filaments only: the row ids are counted from the size of this list
    const std::vector<std::string> physical_colors = plater->get_extruder_colors_from_plater_config(nullptr, false);
    std::vector<std::array<unsigned int, GradientBake::STEPS - 1>> ids;
    bool added = false;
    m_gradient_rows_failed = !bundle->mixed_filaments.ensure_ladder_rows(GradientBake::ladder_pairs(ramp), physical_colors, ids, added);
    if (m_gradient_rows_failed)
        BOOST_LOG_TRIVIAL(warning) << "Gradient brush: could not create the colour steps, filaments in use: "
                                   << bundle->mixed_filaments.total_filaments(physical_colors.size());

    if (added) {
        if (auto *opt = bundle->project_config.option<ConfigOptionString>("mixed_filament_definitions"))
            opt->value = bundle->mixed_filaments.serialize_custom_entries();
        plater->on_filaments_change(physical_colors.size());
        plater->post_slice_state_change_update();
        plater->sidebar().update_color_mix_panel();
    }

    // on_filaments_change() may have shown a dialog
    if (get_state() == On && m_c->selection_info() != nullptr && m_c->selection_info()->model_object() != nullptr)
        refresh_from_model();
    m_parent.set_as_dirty();
    m_parent.request_extra_frame();
}

void GLGizmoMmuSegmentation::apply_gradient_to_whole_part()
{
    if (!gradient_ready())
        return;
    FinishPaintingInteraction();
    m_stroke_start_world.reset();
    m_stroke_end_world.reset();

    wxBusyCursor         wait;
    Plater::TakeSnapshot snapshot(wxGetApp().plater(), "Apply gradient to whole object", UndoRedo::SnapshotType::GizmoAction);
    const ModelObject   *mo  = m_c->selection_info()->model_object();
    size_t               idx = 0;
    for (const ModelVolume *mv : mo->volumes) {
        if (!mv->is_model_part())
            continue;
        if (idx >= m_triangle_selectors.size())
            break;
        TriangleSelectorGUI &selector = *m_triangle_selectors[idx++];
        selector.reset();
        const int facet_count = int(mv->mesh().its.indices.size());
        for (int facet_idx = 0; facet_idx < facet_count; ++facet_idx)
            selector.set_facet(facet_idx, gradient_marker());
        selector.request_update_render_data(true);
    }
    update_model_object();
    m_parent.set_as_dirty();
}

// Repaints everything that carries the marker state. No marker is left afterwards, whatever state the panel is in.
void GLGizmoMmuSegmentation::bake_gradient_markers()
{
    struct Part
    {
        TriangleSelectorGUI *selector;
        Transform3d          trafo; // mesh to world
    };

    const ModelObject        *mo     = m_c->selection_info()->model_object();
    const EnforcerBlockerType marker = gradient_marker();
    if (mo == nullptr || mo->instances.empty())
        return;
    const int           selected_instance = m_parent.get_selection().get_instance_idx();
    const size_t        instance_idx      = selected_instance >= 0 && size_t(selected_instance) < mo->instances.size() ? size_t(selected_instance) : 0;
    const Transform3d   instance_trafo    = mo->instances[instance_idx]->get_transformation().get_matrix();

    std::vector<Part> parts;
    size_t            selector_idx = 0;
    for (const ModelVolume *mv : mo->volumes) {
        if (!mv->is_model_part())
            continue;
        if (selector_idx >= m_triangle_selectors.size())
            break;
        TriangleSelectorGUI *selector = m_triangle_selectors[selector_idx++].get();
        if (selector->has_facets(marker))
            parts.push_back({selector, instance_trafo * mv->get_matrix()});
    }
    if (parts.empty())
        return;

    const GradientBake::Ramp ramp  = gradient_ramp();
    const bool               valid = ramp.valid();

    // Direction of the ramp and the positions along it where it starts and ends, shared by all parts.
    Vec3d  axis = Vec3d::UnitZ();
    double s0   = 0.;
    double s1   = 0.;
    bool   have_range = false;
    if (m_gradient_axis == GradientAxis::LeftRight)
        axis = Vec3d::UnitX();
    else if (m_gradient_axis == GradientAxis::FrontBack)
        axis = Vec3d::UnitY();
    else if (m_gradient_axis == GradientAxis::Stroke && m_tool_type == ToolType::BRUSH && m_stroke_start_world && m_stroke_end_world) {
        const Vec3d  stroke = *m_stroke_end_world - *m_stroke_start_world;
        const double length = stroke.norm();
        if (length >= 1.) {
            axis       = stroke / length;
            s0         = axis.dot(*m_stroke_start_world);
            s1         = s0 + length;
            have_range = true;
        }
    }
    if (!have_range) {
        if (ramp.repeating())
            // the same origin for every stroke, so that separate strokes line up
            s0 = axis.dot(mo->instance_bounding_box(instance_idx).min);
        else {
            s0 = std::numeric_limits<double>::max();
            s1 = std::numeric_limits<double>::lowest();
            for (const Part &part : parts)
                part.selector->for_each_leaf_with_state(marker, [&](const Vec3f &a, const Vec3f &b, const Vec3f &c) {
                    for (const Vec3f *v : {&a, &b, &c}) {
                        const double s = axis.dot(part.trafo * v->cast<double>());
                        s0 = std::min(s0, s);
                        s1 = std::max(s1, s);
                    }
                });
        }
    }

    // Filament ids are looked up now: they move when mixed filaments are added or deleted.
    const auto pairs = GradientBake::ladder_pairs(ramp);
    std::vector<std::array<unsigned int, GradientBake::STEPS - 1>> ids(pairs.size());
    bool rows_exist = false;
    if (const PresetBundle *bundle = wxGetApp().preset_bundle)
        rows_exist = bundle->mixed_filaments.find_ladder_rows(pairs, bundle->filament_presets.size(), ids);
    if (!valid || !rows_exist)
        BOOST_LOG_TRIVIAL(warning) << "Gradient brush: colour steps are missing, painting with plain filaments instead";

    const std::function<long long(double)> bin_of = [&ramp, valid, s0, s1](double s) -> long long {
        return valid ? GradientBake::bin(ramp, s, s0, s1) : 0;
    };
    const size_t max_id = m_extruders_colors.size();
    const std::function<EnforcerBlockerType(long long)> state_of_bin = [&ramp, &pairs, &ids, valid, max_id](long long bin) -> EnforcerBlockerType {
        if (!valid)
            return ramp.stops.empty() ? EnforcerBlockerType::NONE : static_cast<EnforcerBlockerType>(ramp.stops.front());
        const GradientBake::Step step = GradientBake::step_of_bin(ramp, bin);
        if (!step.is_pure()) {
            const auto it = std::find(pairs.begin(), pairs.end(), std::pair<unsigned int, unsigned int>(step.a, step.b));
            if (it != pairs.end()) {
                const unsigned int id = ids[size_t(it - pairs.begin())][size_t(step.k - 1)];
                if (id >= 1 && id <= max_id)
                    return static_cast<EnforcerBlockerType>(id);
            }
        }
        // a pure end of the ramp, or a missing row: the nearer of the two filaments
        return static_cast<EnforcerBlockerType>(step.k * 2 < GradientBake::STEPS ? step.a : step.b);
    };

    constexpr float  min_edge_mm = 0.35f;
    constexpr size_t max_splits  = 300000; // per part
    for (const Part &part : parts) {
        const std::function<double(const Vec3f &)> position_of = [&part, &axis](const Vec3f &v) -> double {
            return axis.dot(part.trafo * v.cast<double>());
        };
        if (!part.selector->bake_ramp(marker, part.trafo, min_edge_mm, position_of, bin_of, state_of_bin, max_splits))
            BOOST_LOG_TRIVIAL(warning) << "Gradient brush: too many triangles, parts of the gradient have coarser steps";
        part.selector->request_update_render_data(true);
    }
}

void GLGizmoMmuSegmentation::render_gradient_ui(float window_width, float max_tooltip_width)
{
    if (!gradient_available())
        return;

    bool enabled = m_gradient_mode;
    if (m_imgui->bbl_checkbox(_L("Gradient"), enabled)) {
        FinishPaintingInteraction();
        m_gradient_mode = enabled;
        m_parent.set_as_dirty();
    }
    if (ImGui::IsItemHovered())
        m_imgui->tooltip(_L("Paint a colour gradient. It becomes part of the painting and stays on the model when you rotate it."), max_tooltip_width);
    if (!m_gradient_mode) {
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1));
        return;
    }

    ImDrawList *draw_list = ImGui::GetWindowDrawList();
    // window_width is the nominal width for eight filament buttons, about twice what the panel really uses; anything
    // that wide would stretch the panel over the model.
    const float width = std::min(window_width, m_imgui->scaled(18.f));

    // Physical filaments: every click appends one colour to the ramp.
    m_imgui->text(_L("Click the colours in order"));
    const size_t num_physical     = std::min(m_mixed_display_context.num_physical, m_extruders_colors.size());
    const size_t buttons_per_line = 8;
    const ImVec2 button_size(ImGui::CalcTextSize("88").x + m_imgui->scaled(0.5f), 0.f);
    for (size_t idx = 0; idx < num_physical; ++idx) {
        if (idx % buttons_per_line != 0)
            ImGui::SameLine();
        const unsigned int        filament_id = unsigned(idx + 1);
        const ColorRGBA          &color       = m_extruders_colors[idx];
        const std::string         button_id   = "##gradient color " + std::to_string(filament_id);
        const ImGuiColorEditFlags flags       = ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoPicker |
                                                ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoBorder;
        if (ImGui::ColorButton(button_id.c_str(), ImGuiWrapper::to_ImVec4(color), flags, button_size) && m_gradient_stops.size() < GradientMaxStops &&
            (m_gradient_stops.empty() || m_gradient_stops.back() != filament_id)) {
            m_gradient_stops.push_back(filament_id);
            gradient_stops_changed();
        }
        const std::string label      = std::to_string(filament_id);
        const ImVec2      label_size = ImGui::CalcTextSize(label.c_str());
        const ImVec2      rect_min   = ImGui::GetItemRectMin();
        const ImVec2      rect_max   = ImGui::GetItemRectMax();
        const ImU32       label_col  = bT601_luminance(ImGuiWrapper::to_ImU32(color)) < 0.51f ? IM_COL32(255, 255, 255, 255) : IM_COL32(0, 0, 0, 255);
        draw_list->AddText(ImVec2((rect_min.x + rect_max.x - label_size.x) / 2.f, (rect_min.y + rect_max.y - label_size.y) / 2.f), label_col, label.c_str());
    }

    // The chosen sequence, with a preview strip of one run of the ramp.
    std::string sequence;
    for (const unsigned int id : m_gradient_stops)
        sequence += (sequence.empty() ? "" : " > ") + std::to_string(id);
    if (m_gradient_repeat && m_gradient_stops.size() > 1)
        sequence += " > " + std::to_string(m_gradient_stops.front()) + " ...";
    ImGui::AlignTextToFramePadding();
    m_imgui->text(_L("Sequence") + ": " + (sequence.empty() ? wxString("-") : wxString(sequence)));
    ImGui::SameLine();
    if (m_imgui->button(_L("Clear") + "##gradient", ImVec2(0.f, 0.f), !m_gradient_stops.empty())) {
        m_gradient_stops.clear();
        gradient_stops_changed();
    }
    if (!m_gradient_stops.empty()) {
        const ImVec2 strip_pos    = ImGui::GetCursorScreenPos();
        const float  strip_height = ImGui::GetFontSize() * 0.6f;
        const size_t count        = m_gradient_stops.size();
        const size_t segments     = std::max<size_t>(m_gradient_repeat ? count : count - 1, 1);
        for (size_t i = 0; i < segments; ++i) {
            const unsigned int from = m_gradient_stops[i % count];
            const unsigned int to   = m_gradient_stops[(i + 1) % count];
            if (from > m_extruders_colors.size() || to > m_extruders_colors.size())
                continue;
            const ImU32 col_from = ImGuiWrapper::to_ImU32(m_extruders_colors[from - 1]);
            const ImU32 col_to   = ImGuiWrapper::to_ImU32(m_extruders_colors[to - 1]);
            draw_list->AddRectFilledMultiColor(ImVec2(strip_pos.x + width * float(i) / float(segments), strip_pos.y),
                                               ImVec2(strip_pos.x + width * float(i + 1) / float(segments), strip_pos.y + strip_height),
                                               col_from, col_to, col_to, col_from);
        }
        ImGui::Dummy(ImVec2(width, strip_height));
    }

    ImGui::AlignTextToFramePadding();
    m_imgui->text(_L("Direction"));
    ImGui::SameLine();
    const std::vector<std::string> directions = {_u8L("Up (height)"), _u8L("Along the stroke"), _u8L("Left-right (X)"), _u8L("Front-back (Y)")};
    int                            direction  = int(m_gradient_axis);
    if (m_imgui->combo(std::string("##gradient_direction"), directions, direction, 0, 0.0f, m_imgui->scaled(9.f)))
        m_gradient_axis = static_cast<GradientAxis>(direction);

    if (m_imgui->bbl_checkbox(_L("Repeat every"), m_gradient_repeat))
        gradient_stops_changed();
    ImGui::SameLine();
    ImGui::PushItemWidth(m_imgui->scaled(4.f));
    ImGui::BBLDragFloat("##gradient_period", &m_gradient_period, 0.5f, GradientPeriodMin, GradientPeriodMax, "%.1f");
    ImGui::PopItemWidth();
    ImGui::SameLine();
    m_imgui->text(_L("mm"));

    // What is missing, or what happens next.
    const GradientBake::Ramp ramp = gradient_ramp();
    if (ramp.stops.size() < 2)
        m_imgui->text_wrapped(_L("Choose at least two colours."), width);
    else if (!ramp.valid())
        m_imgui->text_wrapped(_L("A repeating gradient already runs back into its first colour. Choose the colours again without the first one at the end."), width);
    else if (!gradient_rows_exist()) {
        if (m_gradient_rows_failed) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImGuiWrapper::to_ImVec4(ColorRGB::WARNING()));
            m_imgui->text_wrapped(wxString::Format(_L("The colour steps do not fit: a project can have at most %d filaments, mixed ones included. "
                                                      "Use fewer colours or delete mixed filaments."), int(MAXIMUM_FILAMENT_NUMBER)), width);
            ImGui::PopStyleColor();
        } else
            m_imgui->text_wrapped(_L("The in-between colours have to be created once before you can paint."), width);
        if (m_imgui->button(_L("Create colour steps"), ImVec2(0.f, 0.f), !m_gradient_rows_pending)) {
            // adding filaments rebuilds the sidebar, which must not happen while ImGui renders
            m_gradient_rows_pending = true;
            wxGetApp().CallAfter([this]() { create_gradient_rows(); });
        }
    } else if (!gradient_ready()) {
        // filaments were added or removed and this gizmo has not noticed yet
        m_imgui->text_wrapped(_L("Updating the filament list..."), width);
        if (!m_gradient_rows_pending) {
            m_gradient_rows_pending = true;
            wxGetApp().CallAfter([this]() {
                m_gradient_rows_pending = false;
                if (get_state() == On && m_c->selection_info() != nullptr && m_c->selection_info()->model_object() != nullptr) {
                    FinishPaintingInteraction(); // the reload would drop an unfinished stroke
                    refresh_from_model();
                }
                m_parent.set_as_dirty();
                m_parent.request_extra_frame();
            });
        }
    } else {
        if (m_gradient_repeat)
            m_imgui->text_wrapped(_L("Ready. Paint with the left mouse button."), width);
        else if (m_gradient_axis == GradientAxis::Stroke)
            m_imgui->text_wrapped(_L("Ready. Drag the brush: the gradient runs from where the stroke begins to where it ends. "
                                     "A single click or a fill runs from bottom to top."), width);
        else
            m_imgui->text_wrapped(_L("Ready. Every stroke gets its own gradient over the area it paints."), width);
        if (m_imgui->button(_L("Apply to whole object"), ImVec2(0.f, 0.f), true))
            apply_gradient_to_whole_part();
        if (ImGui::IsItemHovered())
            m_imgui->tooltip(_L("Replaces the colour painting on all parts of this object. Undo brings it back."), max_tooltip_width);
    }
    ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1));
}

void GLGizmoMmuSegmentation::update_model_object()
{
    // before anything is saved: the gradient marker must never reach the model
    bake_gradient_markers();

    bool updated = false;
    ModelObject* mo = m_c->selection_info()->model_object();
    int idx = -1;
    for (ModelVolume* mv : mo->volumes) {
        if (! mv->is_model_part())
            continue;
        ++idx;
        updated |= mv->mmu_segmentation_facets.set(*m_triangle_selectors[idx].get());
    }

    if (updated) {
        const size_t num_physical = static_cast<size_t>(std::max(wxGetApp().filaments_cnt(), 0));
        size_t       num_total    = num_physical;
        if (wxGetApp().preset_bundle != nullptr)
            num_total = wxGetApp().preset_bundle->mixed_filaments.total_filaments(num_physical);

        size_t max_used_state = 0;
        for (const ModelVolume *mv : mo->volumes) {
            if (!mv->is_model_part())
                continue;
            const auto &used_states = mv->mmu_segmentation_facets.get_data().used_states;
            for (size_t state_idx = static_cast<size_t>(EnforcerBlockerType::Extruder1); state_idx < used_states.size(); ++state_idx) {
                if (used_states[state_idx])
                    max_used_state = std::max(max_used_state, state_idx);
            }
        }

        if (max_used_state > num_physical) {
            BOOST_LOG_TRIVIAL(warning) << "GLGizmoMmuSegmentation::update_model_object painted virtual extruder state detected"
                                       << " max_used_state=" << max_used_state
                                       << " physical_filaments=" << num_physical
                                       << " total_filaments=" << num_total;
        }

        const ModelObjectPtrs &mos = wxGetApp().model().objects;
        size_t obj_idx = std::find(mos.begin(), mos.end(), mo) - mos.begin();
        wxGetApp().obj_list()->update_info_items(obj_idx);
        wxGetApp().plater()->get_partplate_list().notify_instance_update(obj_idx, 0);
        m_parent.post_event(SimpleEvent(EVT_GLCANVAS_SCHEDULE_BACKGROUND_PROCESS));
        wxGetApp().plater()->notify_filament_usage_changed();
    }
}

void GLGizmoMmuSegmentation::init_model_triangle_selectors()
{
    const ModelObject *mo = m_c->selection_info()->model_object();
    // Model data replaces these selectors, so drop the active stroke instead of writing it back.
    ResetPaintingStroke();
    DetachTriangleSelectorGlResources();
    m_triangle_selectors.clear();
    m_heightRangeIndices.clear();
    m_volumes_extruder_idxs.clear();

    // Don't continue when extruders colors are not initialized
    if(m_extruders_colors.empty())
        return;

    // BBS: Don't continue when model object is null
    if (mo == nullptr)
        return;

    for (const ModelVolume *mv : mo->volumes) {
        if (!mv->is_model_part())
            continue;

        const std::vector<ColorRGBA> ebt_colors = build_ebt_colors(mv->extruder_id());

        // This mesh does not account for the possible Z up SLA offset.
        const TriangleMesh* mesh = &mv->mesh();
        m_triangle_selectors.emplace_back(
            std::make_unique<TriangleSelectorPatch>(*mesh, ebt_colors, 0.2, true));
        // Reset of TriangleSelector is done inside TriangleSelectorMmGUI's constructor, so we don't need it to perform it again in deserialize().
        EnforcerBlockerType max_ebt = (EnforcerBlockerType)std::min(m_extruders_colors.size(), (size_t)EnforcerBlockerType::ExtruderMax);
        m_triangle_selectors.back()->deserialize(mv->mmu_segmentation_facets.get_data(), false, max_ebt);
        m_triangle_selectors.back()->request_update_render_data();
        m_triangle_selectors.back()->set_wireframe_needed(true);
        m_volumes_extruder_idxs.push_back(mv->extruder_id());
    }
}

void GLGizmoMmuSegmentation::update_triangle_selectors_colors()
{
    if (m_extruders_colors.empty())
        return;
    for (int i = 0; i < m_triangle_selectors.size(); i++) {
        TriangleSelectorPatch* selector = dynamic_cast<TriangleSelectorPatch*>(m_triangle_selectors[i].get());
        if (!selector) continue;
        selector->set_ebt_colors(build_ebt_colors(m_volumes_extruder_idxs[i]));
    }
}

void GLGizmoMmuSegmentation::update_from_model_object(bool first_update)
{
    wxBusyCursor wait;

    // Extruder colors need to be reloaded before calling init_model_triangle_selectors to render painted triangles
    // using colors from loaded 3MF and not from printer profile in Slicer.
    const std::vector<ColorRGBA> current_extruder_colors = get_extruders_colors();
    if (int prev_extruders_count = int(m_extruders_colors.size());
        prev_extruders_count != int(current_extruder_colors.size()) || current_extruder_colors != m_extruders_colors)
        this->init_extruders_data(current_extruder_colors);

    this->init_model_triangle_selectors();
}

void GLGizmoMmuSegmentation::tool_changed(wchar_t old_tool, wchar_t new_tool)
{
    const bool pointerPreviewEnabled = new_tool == ImGui::TriangleButtonIcon;
    for (const std::unique_ptr<TriangleSelectorGUI>& triangleSelector : m_triangle_selectors)
        triangleSelector->SetPointerPreviewEnabled(pointerPreviewEnabled);

    if ((old_tool == ImGui::GapFillIcon && new_tool == ImGui::GapFillIcon) ||
        (old_tool != ImGui::GapFillIcon && new_tool != ImGui::GapFillIcon))
        return;

    for (auto& selector_ptr : m_triangle_selectors) {
        TriangleSelectorPatch* tsp = dynamic_cast<TriangleSelectorPatch*>(selector_ptr.get());
        if (!tsp) continue;
        tsp->set_filter_state(new_tool == ImGui::GapFillIcon);
    }
}

PainterGizmoType GLGizmoMmuSegmentation::get_painter_type() const
{
    return PainterGizmoType::MM_SEGMENTATION;
}

// BBS
ColorRGBA GLGizmoMmuSegmentation::get_cursor_hover_color() const
{
    if (gradient_active())
        return gradient_marker_color();
    if (m_selected_extruder_idx < m_display_filament_ids.size()) {
        const unsigned int actual_filament_id = m_display_filament_ids[m_selected_extruder_idx];
        if (actual_filament_id >= 1 && actual_filament_id <= m_extruders_colors.size())
            return m_extruders_colors[actual_filament_id - 1];
    }
    return m_extruders_colors.empty() ? ColorRGBA() : m_extruders_colors[0];
}

void GLGizmoMmuSegmentation::on_set_state()
{
    GLGizmoPainterBase::on_set_state();

    if (get_state() == Off) {
        ModelObject* mo = m_c->selection_info()->model_object();
        if (mo) Slic3r::save_object_mesh(*mo);
        m_parent.post_event(SimpleEvent(EVT_GLCANVAS_FORCE_UPDATE));
    }
}

wxString GLGizmoMmuSegmentation::handle_snapshot_action_name(bool shift_down, GLGizmoPainterBase::Button button_down) const
{
    wxString action_name;
    if (shift_down)
        action_name = _L("Remove painted color");
    else if (gradient_ready())
        action_name = _L("Painted color gradient");
    else {
        action_name        = GUI::format(_L("Painted using: Filament %1%"), m_selected_extruder_idx + 1);
    }
    return action_name;
}

void GLMmSegmentationGizmo3DScene::release_geometry() {
    if (this->vertices_VBO_id) {
        glsafe(::glDeleteBuffers(1, &this->vertices_VBO_id));
        this->vertices_VBO_id = 0;
    }
    for(auto &triangle_indices_VBO_id : triangle_indices_VBO_ids) {
        glsafe(::glDeleteBuffers(1, &triangle_indices_VBO_id));
        triangle_indices_VBO_id = 0;
    }

    this->clear();
}

void GLMmSegmentationGizmo3DScene::render(size_t triangle_indices_idx) const
{
    assert(triangle_indices_idx < this->triangle_indices_VBO_ids.size());
    assert(this->triangle_patches.size() == this->triangle_indices_VBO_ids.size());
    assert(this->vertices_VBO_id != 0);
    assert(this->triangle_indices_VBO_ids[triangle_indices_idx] != 0);

    GLShaderProgram* shader = wxGetApp().get_current_shader();
    if (shader == nullptr)
        return;

    // the following binding is needed to set the vertex attributes
    glsafe(::glBindBuffer(GL_ARRAY_BUFFER, this->vertices_VBO_id));
    const GLint position_id = shader->get_attrib_location("v_position");
    if (position_id != -1) {
        glsafe(::glVertexAttribPointer(position_id, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (GLvoid*)0));
        glsafe(::glEnableVertexAttribArray(position_id));
    }

    // Render using the Vertex Buffer Objects.
    if (this->triangle_indices_VBO_ids[triangle_indices_idx] != 0 &&
        this->triangle_indices_sizes[triangle_indices_idx] > 0) {
        glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->triangle_indices_VBO_ids[triangle_indices_idx]));
        glsafe(::glDrawElements(GL_TRIANGLES, GLsizei(this->triangle_indices_sizes[triangle_indices_idx]), GL_UNSIGNED_INT, nullptr));
        glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
    }

    if (position_id != -1)
        glsafe(::glDisableVertexAttribArray(position_id));

    glsafe(::glBindBuffer(GL_ARRAY_BUFFER, 0));
}

void GLMmSegmentationGizmo3DScene::finalize_vertices()
{
    assert(this->vertices_VBO_id == 0);
    if (!this->vertices.empty()) {
        glsafe(::glGenBuffers(1, &this->vertices_VBO_id));
        glsafe(::glBindBuffer(GL_ARRAY_BUFFER, this->vertices_VBO_id));
        glsafe(::glBufferData(GL_ARRAY_BUFFER, this->vertices.size() * sizeof(float), this->vertices.data(), GL_STATIC_DRAW));
        glsafe(::glBindBuffer(GL_ARRAY_BUFFER, 0));
        this->vertices.clear();
    }
}

void GLMmSegmentationGizmo3DScene::finalize_triangle_indices()
{
    triangle_indices_VBO_ids.resize(this->triangle_patches.size());
    triangle_indices_sizes.resize(this->triangle_patches.size());
    assert(std::all_of(triangle_indices_VBO_ids.cbegin(), triangle_indices_VBO_ids.cend(), [](const auto &ti_VBO_id) { return ti_VBO_id == 0; }));

    for (size_t buffer_idx = 0; buffer_idx < this->triangle_patches.size(); ++buffer_idx) {
        std::vector<int>& triangle_indices = this->triangle_patches[buffer_idx].triangle_indices;
        triangle_indices_sizes[buffer_idx] = triangle_indices.size();
        if (!triangle_indices.empty()) {
            glsafe(::glGenBuffers(1, &this->triangle_indices_VBO_ids[buffer_idx]));
            glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->triangle_indices_VBO_ids[buffer_idx]));
            glsafe(::glBufferData(GL_ELEMENT_ARRAY_BUFFER, triangle_indices.size() * sizeof(int), triangle_indices.data(), GL_STATIC_DRAW));
            glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
            triangle_indices.clear();
        }
    }
}

void GLGizmoMmuSegmentation::render_filament_remap_ui(float window_width, float max_tooltip_width)
{
    size_t n_extr = std::min((size_t)EnforcerBlockerType::ExtruderMax, m_display_filament_ids.size());

    const std::string max_label = std::to_string(std::max<size_t>(n_extr, 1));
    const ImVec2 max_label_size = ImGui::CalcTextSize(max_label.c_str(), NULL, true);
    const ImVec2 button_size(max_label_size.x + m_imgui->scaled(0.5f), 0.f);
    const int max_items_per_line = 8;
    const float item_width = button_size.x + m_imgui->scaled(1.5f);
    const float start_pos_x = ImGui::GetCursorPosX();

    for (int src = 0; src < (int)n_extr; ++src) {
        const unsigned int dst_filament_id = m_extruder_remap[src] < m_display_filament_ids.size() ? m_display_filament_ids[m_extruder_remap[src]] : 0;
        if (dst_filament_id == 0 || dst_filament_id > m_extruders_colors.size())
            continue;
        const ColorRGBA &dst_col = m_extruders_colors[dst_filament_id - 1];
        ImVec4 col_vec = ImGuiWrapper::to_ImVec4(dst_col);

        if (src % max_items_per_line != 0) {
            ImGui::SameLine(start_pos_x + item_width * (src % max_items_per_line));
        }
        std::string btn_id = "##remap_src_" + std::to_string(src);
        
        ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoInputs |
                                    ImGuiColorEditFlags_NoLabel  | ImGuiColorEditFlags_NoPicker |
                                    ImGuiColorEditFlags_NoTooltip;
        if (m_selected_extruder_idx != src) flags |= ImGuiColorEditFlags_NoBorder;
        
        #ifdef __APPLE__
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGuiWrapper::COL_ORCA);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0);
            bool clicked = ImGui::ColorButton(btn_id.c_str(), col_vec, flags, button_size);
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(1);
        #else
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGuiWrapper::COL_ORCA);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2.0);
            bool clicked = ImGui::ColorButton(btn_id.c_str(), col_vec, flags, button_size);
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(1);
        #endif

        // overlay destination number with proper contrast calculation
        std::string dst_txt = std::to_string(m_extruder_remap[src] + 1);
        float gray = 0.299f * dst_col.r() + 0.587f * dst_col.g() + 0.114f * dst_col.b();
        ImVec2 txt_sz = ImGui::CalcTextSize(dst_txt.c_str());
        ImVec2 pos = ImGui::GetItemRectMin();
        ImVec2 size = ImGui::GetItemRectSize();
        
        if (gray * 255.f < 80.f)
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(pos.x + (size.x - txt_sz.x) * 0.5f, pos.y + (size.y - txt_sz.y) * 0.5f),
                IM_COL32(255,255,255,255), dst_txt.c_str());
        else
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(pos.x + (size.x - txt_sz.x) * 0.5f, pos.y + (size.y - txt_sz.y) * 0.5f),
                IM_COL32(0,0,0,255), dst_txt.c_str());

        // popup with possible destinations
        std::string pop_id = "popup_" + std::to_string(src);
        if (clicked) {
            // Calculate popup position centered below the current button
            ImVec2 button_pos = ImGui::GetItemRectMin();
            ImVec2 button_size = ImGui::GetItemRectSize();
            ImVec2 popup_pos(button_pos.x + button_size.x * 0.5f, button_pos.y + button_size.y);
            
            // Set popup styling BEFORE opening popup
            ImGui::SetNextWindowPos(popup_pos, ImGuiCond_Appearing, ImVec2(0.5f, -0.1f));
            ImGui::SetNextWindowBgAlpha(1.0f); // Ensure full opacity
            ImGui::OpenPopup(pop_id.c_str());
        }
        
        // Apply popup styling before BeginPopup using standard Orca colors
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_PopupBg, m_is_dark_mode ? ImGuiWrapper::COL_WINDOW_BG_DARK : ImGuiWrapper::COL_WINDOW_BG);
        ImGui::PushStyleColor(ImGuiCol_Border, m_is_dark_mode ? ImVec4(0.5f, 0.5f, 0.5f, 1.0f) : ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
        
        if (ImGui::BeginPopup(pop_id.c_str())) {
            const float popup_start_pos_x = ImGui::GetCursorPosX();
            
            for (int dst = 0; dst < (int)n_extr; ++dst) {
                const unsigned int popup_filament_id = m_display_filament_ids[dst];
                if (popup_filament_id == 0 || popup_filament_id > m_extruders_colors.size())
                    continue;
                const ColorRGBA &dst_col_popup = m_extruders_colors[popup_filament_id - 1];
                ImVec4 dst_vec = ImGuiWrapper::to_ImVec4(dst_col_popup);
                if (dst % max_items_per_line != 0)
                    ImGui::SameLine(popup_start_pos_x + item_width * (dst % max_items_per_line));
                std::string dst_btn = "##dst_" + std::to_string(src) + "_" + std::to_string(dst);
                
                // Apply same styling to destination buttons
                ImGuiColorEditFlags dst_flags = ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoInputs |
                                               ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoPicker |
                                               ImGuiColorEditFlags_NoTooltip;
                // Show border for currently selected destination filament
                if (m_extruder_remap[src] != dst) dst_flags |= ImGuiColorEditFlags_NoBorder;
                
                #ifdef __APPLE__
                    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGuiWrapper::COL_ORCA);
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0);
                    bool dst_clicked = ImGui::ColorButton(dst_btn.c_str(), dst_vec, dst_flags, button_size);
                    ImGui::PopStyleVar(2);
                    ImGui::PopStyleColor(1);
                #else
                    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGuiWrapper::COL_ORCA);
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0);
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2.0);
                    bool dst_clicked = ImGui::ColorButton(dst_btn.c_str(), dst_vec, dst_flags, button_size);
                    ImGui::PopStyleVar(2);
                    ImGui::PopStyleColor(1);
                #endif
                
                // overlay destination number on popup buttons
                std::string dst_num_txt = std::to_string(dst + 1);
                float dst_gray = 0.299f * dst_col_popup.r() + 0.587f * dst_col_popup.g() + 0.114f * dst_col_popup.b();
                ImVec2 dst_txt_sz = ImGui::CalcTextSize(dst_num_txt.c_str());
                ImVec2 dst_pos = ImGui::GetItemRectMin();
                ImVec2 dst_size = ImGui::GetItemRectSize();
                
                if (dst_gray * 255.f < 80.f)
                    ImGui::GetWindowDrawList()->AddText(
                        ImVec2(dst_pos.x + (dst_size.x - dst_txt_sz.x) * 0.5f, dst_pos.y + (dst_size.y - dst_txt_sz.y) * 0.5f),
                        IM_COL32(255,255,255,255), dst_num_txt.c_str());
                else
                    ImGui::GetWindowDrawList()->AddText(
                        ImVec2(dst_pos.x + (dst_size.x - dst_txt_sz.x) * 0.5f, dst_pos.y + (dst_size.y - dst_txt_sz.y) * 0.5f),
                        IM_COL32(0,0,0,255), dst_num_txt.c_str());
                
                if (dst_clicked)
                {
                    m_extruder_remap[src] = dst;
                    // update the source button color immediately
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndPopup();
        }
        
        // Clean up popup styling (always pop, whether popup was open or not)
        ImGui::PopStyleColor(2); // PopupBg and Border
        ImGui::PopStyleVar(2);   // PopupRounding and PopupBorderSize
    }

    ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.3f));

    if (m_imgui->button(m_desc.at("remap"))) {
        remap_filament_assignments();
        m_show_filament_remap_ui = false;
    }

    ImGui::SameLine();
    if (m_imgui->button(m_desc.at("cancel_remap")))
        m_show_filament_remap_ui = false;
}

void GLGizmoMmuSegmentation::remap_filament_assignments()
{
    if (m_extruder_remap.empty())
        return;

    constexpr size_t MAX_EBT = (size_t)EnforcerBlockerType::ExtruderMax;
    EnforcerBlockerStateMap state_map;

    // identity mapping by default
    for (size_t i = 0; i <= MAX_EBT; ++i)
        state_map[i] = static_cast<EnforcerBlockerType>(i);

    size_t n_extr = std::min({m_extruder_remap.size(), m_display_filament_ids.size(), MAX_EBT});
    bool   any_change = false;
    for (size_t src = 0; src < n_extr; ++src) {
        const size_t dst = m_extruder_remap[src];
        if (dst >= m_display_filament_ids.size())
            continue;

        const unsigned int src_state = m_display_filament_ids[src];
        const unsigned int dst_state = m_display_filament_ids[dst];
        if (src_state == 0 || dst_state == 0 || src_state == dst_state)
            continue;

        state_map[src_state] = static_cast<EnforcerBlockerType>(dst_state);
        if (src_state == 1)
            state_map[0] = static_cast<EnforcerBlockerType>(dst_state);

        any_change = true;
    }
    if (!any_change)
        return;

    Plater::TakeSnapshot snapshot(wxGetApp().plater(),
                                  "Remap filament assignments",
                                  UndoRedo::SnapshotType::GizmoAction);

    bool updated = false;
    int idx = -1;
    ModelObject* mo = m_c->selection_info()->model_object();
    if (!mo) return;

    for (ModelVolume* mv : mo->volumes) {
        if (!mv->is_model_part()) continue;
        ++idx;
        TriangleSelectorGUI* ts = m_triangle_selectors[idx].get();
        if (!ts) continue;
        ts->remap_triangle_state(state_map);
        ts->request_update_render_data(true);
        updated = true;
    }

    if (updated) {
        wxGetApp().plater()->get_notification_manager()->push_notification(
            _L("Filament remapping finished.").ToStdString());
        update_model_object();
        m_parent.set_as_dirty();
    }
}

} // namespace Slic3r
