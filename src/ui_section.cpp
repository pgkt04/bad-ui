#include "ui_section.h"

ui_section::ui_section(const char* name, bool expanded) : m_name(name), m_expanded(expanded)
{
  set_focusable(true);
}

void ui_section::set_expanded(bool expanded)
{
  if (m_expanded == expanded)
    return;
  m_expanded = expanded;
  m_pressed = false;
  invalidate_layout();
  if (!expanded)
    cancel_children();
}

ui_dimension ui_section::hit_area()
{
  auto area = get_dimensions();
  if (auto style = get_style())
  {
    area.m_h = m_header_height;
    area.m_w = area.m_w > style->m_padding ? area.m_w - style->m_padding : 0.f;
  }
  return area;
}

float ui_section::get_row_height(const ui_style& style) const
{
  return ui_object::get_row_height(style) + (m_expanded ? rows_height(style) : 0.f);
}

float ui_section::get_min_width(std::shared_ptr<ui_style> style)
{
  auto header = style->measure_text(m_name.c_str(), get_font(*style)) + ui_object::get_row_height(*style) + 2.f * style->m_padding;
  auto children = m_expanded ? ui_parent::get_min_width(style) : 0.f;
  return header > children ? header : children;
}

void ui_section::cancel_input()
{
  m_pressed = false;
  ui_parent::cancel_input();
}

void ui_section::input(ui_input& input)
{
  if (!get_style() || !get_visible() || !get_enabled())
    return;

  if (input.keyboard())
  {
    if (input.key != ui_key_enter && input.key != ui_key_space && input.key != ui_key_left && input.key != ui_key_right)
      return;
    auto expand = input.key == ui_key_right || (input.key != ui_key_left && !m_expanded);
    input.handled = true;
    if (expand != m_expanded)
    {
      set_expanded(expand);
      notify_change();
    }
    return;
  }

  auto header = hit_area();
  auto inside = UI_IN_AREA(input.mouse, header);
  if (take_fresh_press(input) && inside)
    m_pressed = true;
  if (m_pressed)
  {
    input.handled = true;
    if (!input.mouse.buttons[ui_button_left])
    {
      m_pressed = false;
      if (inside)
      {
        set_expanded(!m_expanded);
        notify_change();
      }
    }
    return;
  }
  input_children(input, false);
}

bool ui_section::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  if (begin_layout(*style))
  {
    m_header_height = ui_object::get_row_height(*style);
    if (m_expanded)
      layout_rows(style, m_header_height, true);
  }
  think_children(style);
  return true;
}

void ui_section::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  auto header = hit_area();
  auto chevron = header;
  chevron.m_w = chevron.m_h;
  draw->push_clip(header);
  draw->draw_rectangle(header, m_pressed ? style->m_accent : style->m_foreground);
  draw->draw_chevron(chevron, m_expanded, style->m_text);
  draw->draw_text(m_name.c_str(), header.m_x + chevron.m_w, header.m_y, style->m_text, get_font(*style), header.m_h);
  draw->pop_clip();
  render_children(draw, false);
}
