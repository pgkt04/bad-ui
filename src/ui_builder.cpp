#include "ui_builder.h"
#include "ui_button.h"
#include "ui_checkbox.h"
#include "ui_color_picker.h"
#include "ui_dropdown.h"
#include "ui_edit.h"
#include "ui_group.h"
#include "ui_misc.h"
#include "ui_plot.h"
#include "ui_section.h"
#include "ui_separator.h"
#include "ui_slider.h"
#include "ui_tab.h"
#include "ui_text.h"

ui_custom::ui_custom(float height, painter paint, handler handle)
  : m_height(height), m_paint(std::move(paint)), m_handle(std::move(handle))
{
  set_focusable(bool(m_handle));
}

float ui_custom::get_row_height(const ui_style& style) const
{
  return m_height > 0.f ? m_height : style.m_control_height;
}

bool ui_custom::think(std::shared_ptr<ui_style> style)
{
  set_style(std::move(style));
  return true;
}

void ui_custom::input(ui_input& event)
{
  if (!m_handle)
    return;
  auto area = get_dimensions();
  area.m_w -= get_style()->m_padding;
  if (event.keyboard() || (UI_IN_AREA(event.mouse, area)))
    m_handle(event, area);
}

void ui_custom::render(std::shared_ptr<ui_draw> draw)
{
  auto area = get_dimensions();
  auto style = get_style();
  area.m_w -= style->m_padding;
  draw->push_clip(area);
  m_paint(*draw, area, *style);
  draw->pop_clip();
}

ui_tab& ui_builder::tab(const char* name) { return add<ui_tab>(name); }
ui_group& ui_builder::group(bool visible) { return add<ui_group>(visible); }
ui_section& ui_builder::group(const char* name, bool expanded) { return add<ui_section>(name, expanded); }
ui_text& ui_builder::text(const char* label, ui_font font) { return add<ui_text>(label, font); }
ui_separator& ui_builder::separator(const char* name) { return add<ui_separator>(name); }
ui_button& ui_builder::button(const char* name, std::function<void()> callback) { return add<ui_button>(name, std::move(callback)); }
ui_checkbox& ui_builder::checkbox(const char* name, bool* checked) { return add<ui_checkbox>(name, checked); }
ui_slider& ui_builder::slider(const char* name, float* value, float low, float high) { return add<ui_slider>(name, value, low, high); }
ui_slider& ui_builder::slider(const char* name, int* value, int low, int high) { return add<ui_slider>(name, value, low, high); }
ui_dropdown& ui_builder::dropdown(const char* name, const char** items, int count, int* selected) { return add<ui_dropdown>(name, items, count, selected); }
ui_color_picker& ui_builder::color_picker(const char* name, ui_color* value) { return add<ui_color_picker>(name, value); }
ui_text_input& ui_builder::input_text(const char* name, std::string* value) { return add<ui_text_input>(name, value); }
ui_input_float& ui_builder::input_float(const char* name, float* value) { return add<ui_input_float>(name, value); }
ui_input_int& ui_builder::input_int(const char* name, int* value) { return add<ui_input_int>(name, value); }
ui_drag_float& ui_builder::drag_float(const char* name, float* value, float speed) { return add<ui_drag_float>(name, value, speed); }
ui_drag_int& ui_builder::drag_int(const char* name, int* value, float speed) { return add<ui_drag_int>(name, value, speed); }
ui_vec2& ui_builder::vec2(const char* name, float* values, float speed) { return add<ui_vec2>(name, values, speed); }
ui_vec3& ui_builder::vec3(const char* name, float* values, float speed) { return add<ui_vec3>(name, values, speed); }
ui_vec4& ui_builder::vec4(const char* name, float* values, float speed) { return add<ui_vec4>(name, values, speed); }
ui_keybind& ui_builder::keybind(const char* name, int* key) { return add<ui_keybind>(name, key); }
ui_progress& ui_builder::progress(const char* name, const float* value, float maximum) { return add<ui_progress>(name, value, maximum); }
ui_plot& ui_builder::plot(const char* name, std::size_t capacity, float height, const char* unit) { return add<ui_plot>(name, capacity, height, unit); }
ui_custom& ui_builder::custom(float height, ui_custom::painter paint, ui_custom::handler handle)
{
  return add<ui_custom>(height, std::move(paint), std::move(handle));
}
