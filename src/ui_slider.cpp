#include "ui_slider.h"

#include <cstdio>

static float clamp_slider_value(float value)
{
  if (value < 0.f)
    return 0.f;

  if (value > 1.f)
    return 1.f;

  return value;
}

float ui_slider::value_space(const ui_style& style) const
{
  return m_show_value ? style.measure_text("0.00", get_value_font(style)) + style.m_padding : 0.f;
}

float ui_slider::get_row_height(const ui_style& style) const
{
  return m_show_value ? ui_field::get_row_height(style) : ui_object::get_row_height(style);
}

float ui_slider::get_min_width(std::shared_ptr<ui_style> style)
{
  return label_width(*style) + value_space(*style) + style->m_padding + 24.f;
}

ui_slider::ui_slider(const char* name, float* value, bool show_value) : ui_field(name)
{
  m_value = value;
  m_show_value = show_value;
}

bool ui_slider::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);

  return true;
}

void ui_slider::input(ui_input& input)
{
  auto style = get_style();
  if (!style)
    return;

  auto slider_area = field_area(*style, value_space(*style));
  auto fresh_press = take_fresh_press(input);

  if (!input.mouse.buttons[ui_button_left])
  {
    set_selected(false);
    return;
  }

  if (!get_selected() && fresh_press && UI_IN_AREA(input.mouse, slider_area))
    set_selected(true);

  if (get_selected())
  {
    if (slider_area.m_w > 0.f)
      *m_value = clamp_slider_value((input.mouse.pos_x - slider_area.m_x) / slider_area.m_w);

    // Keep the drag captured so no other control reacts until release.
    //
    input.handled = true;
  }
}

void ui_slider::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto style = get_style();

  if (!style)
    return;

  auto dim = get_dimensions();
  auto slider_area = field_area(*style, value_space(*style));
  auto value = clamp_slider_value(*m_value);

  // Line style track: thin dim line for the remaining range, thicker accent
  // line for the filled range, and a vertical tick as the handle. The input
  // hit area stays the full row height so the track is easy to grab.
  //
  auto center_y = slider_area.m_y + slider_area.m_h * 0.5f;
  auto fill_w = slider_area.m_w * value;

  if (fill_w < slider_area.m_w)
    draw_ptr->draw_rectangle(ui_dimension(slider_area.m_x + fill_w, center_y - 1.f, slider_area.m_w - fill_w, 2.f), style->m_foreground);

  if (fill_w > 0.f)
    draw_ptr->draw_rectangle(ui_dimension(slider_area.m_x, center_y - 2.f, fill_w, 4.f), style->m_accent);

  // Tick handle rides the end of the fill; kept inside the track so it never
  // clips outside the control at 0 or 1.
  //
  auto tick_w = 4.f;
  auto tick_h = slider_area.m_h * 0.8f;
  auto tick_x = slider_area.m_x + (slider_area.m_w - tick_w) * value;
  draw_ptr->draw_rectangle(ui_dimension(tick_x, center_y - tick_h * 0.5f, tick_w, tick_h), style->m_accent);

  if (slider_area.m_x > dim.m_x)
    draw_ptr->draw_text(m_name, dim.m_x, dim.m_y, style->m_text, get_font(*style), dim.m_h);

  if (m_show_value)
  {
    char label[16];
    std::snprintf(label, sizeof(label), "%.2f", value);
    draw_ptr->draw_text(label, slider_area.m_x + slider_area.m_w + style->m_padding, dim.m_y,
      style->m_text, get_value_font(*style), dim.m_h);
  }
}
