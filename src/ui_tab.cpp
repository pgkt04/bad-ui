#include "ui_tab.h"

static float clamp_tab_channel(float value)
{
  if (value < 0.f)
    return 0.f;

  if (value > 255.f)
    return 255.f;

  return value;
}

static ui_color selected_tab_color(ui_color color)
{
  return ui_color(
    clamp_tab_channel(color.m_r + 35.f),
    clamp_tab_channel(color.m_g + 35.f),
    clamp_tab_channel(color.m_b + 35.f),
    color.m_a
  );
}

static float rounded_tab_text_offset(ui_dimension dimensions, ui_dimension parent_dimensions, std::shared_ptr<ui_style> style)
{
  if (!style || !style->m_window_rounding_enabled)
    return 0.f;

  if (dimensions.m_x > parent_dimensions.m_x + 0.5f || dimensions.m_y > parent_dimensions.m_y + style->m_window_title_height + 0.5f)
    return 0.f;

  auto max_radius = parent_dimensions.m_w < parent_dimensions.m_h ? parent_dimensions.m_w * 0.5f : parent_dimensions.m_h * 0.5f;
  return max_radius * style->m_window_rounding * 0.5f;
}

ui_tab::ui_tab(const char* name) : m_name(name)
{
  set_dynamic(true);
  set_is_tab(true);
  set_focusable(true);
  m_font_role = &ui_style::m_tab_font;
  set_scroll_enabled(true);
}

float ui_tab::get_button_width(const ui_style& style) const
{
  return style.measure_text(m_name.c_str(), get_font(style)) + style.m_padding * 2.f;
}

void ui_tab::push(std::shared_ptr<ui_object> object)
{
  add_child(std::move(object));
}

ui_dimension ui_tab::hit_area()
{
  auto area = get_dimensions();
  area.m_h = get_tab_height();
  return area;
}

ui_dimension ui_tab::content_area() const
{
  auto area = get_dimensions();
  auto parent = get_parent_dimensions();
  area.m_x = parent.m_x;
  area.m_w = parent.m_w;
  area.m_y += get_tab_height();
  area.m_h = area.m_h > get_tab_height() ? area.m_h - get_tab_height() : 0.f;
  return area;
}

bool ui_tab::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);
  if (get_selected())
  {
    handle_relocations(style_ptr);
    think_children(style_ptr);
  }
  return true;
}

void ui_tab::cancel_input()
{
  m_button_pressed = false;
  ui_parent::cancel_input();
}

void ui_tab::input(ui_input& input)
{
  if (!get_style() || !get_visible() || !get_enabled())
    return;

  auto activate = input.key == ui_key_enter || input.key == ui_key_space;
  if (!input.keyboard())
  {
    auto button = hit_area();
    auto inside = UI_IN_AREA(input.mouse, button);
    if (take_fresh_press(input) && inside)
      m_button_pressed = true;
    if (m_button_pressed)
    {
      input.handled = true;
      if (input.mouse.buttons[ui_button_left])
        return;
      m_button_pressed = false;
      activate = inside;
    }
    else
      input_children(input);
  }
  if (activate)
  {
    input.handled = true;
    if (!get_selected())
    {
      set_selected(true);
      notify_change();
    }
  }
}

void ui_tab::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto tab_area = hit_area();
  auto style = get_style();
  auto color = get_selected() ? selected_tab_color(style->m_foreground) : style->m_foreground;

  draw_ptr->draw_rectangle(tab_area, color);
  auto text_x = tab_area.m_x + style->m_padding + rounded_tab_text_offset(tab_area, get_parent_dimensions(), style);
  draw_ptr->push_clip(tab_area);
  draw_ptr->draw_text(m_name.c_str(), text_x, tab_area.m_y, style->m_text, get_font(*style), tab_area.m_h);
  draw_ptr->pop_clip();
  render_children(draw_ptr);
}
