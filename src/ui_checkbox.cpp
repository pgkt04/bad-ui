#include "ui_checkbox.h"

ui_checkbox::ui_checkbox(const char* name, bool* checked)
{
  m_name = name;
  m_checked = checked;
}

bool ui_checkbox::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);
  return true;
}

void ui_checkbox::input(ui_input& input)
{
  auto style = get_style();
  if (!style)
    return;

  auto box_area = get_dimensions();
  auto width = box_area.m_h + style->m_padding + style->measure_text(m_name, get_font(*style));
  if (width < box_area.m_w)
    box_area.m_w = width;
  auto fresh_press = take_fresh_press(input);

  if (!input.mouse.buttons[ui_button_left])
  {
    if (get_selected())
    {
      set_selected(false);
      *m_checked = !(*m_checked);
    }

    return;
  }

  if (fresh_press && UI_IN_AREA(input.mouse, box_area))
    set_selected(true);

  // Keep the press captured so no other control reacts until release.
  //
  if (get_selected())
    input.handled = true;
}

void ui_checkbox::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto style = get_style();

  if (!style)
    return;

  // we define the w and h here, since we are actually reserved the entire row
  //
  auto dim = get_dimensions();
  dim.m_w = dim.m_h;

  auto base_col = style->m_foreground;

  if (*m_checked)
    base_col = style->m_accent;

  draw_ptr->draw_rectangle(dim, base_col);
  draw_ptr->draw_text(m_name, dim.m_x + dim.m_w + style->m_padding,
    dim.m_y, style->m_text, get_font(*style), dim.m_h);
}

float ui_checkbox::get_min_width(std::shared_ptr<ui_style> style)
{
  return get_row_height(*style) + style->measure_text(m_name, get_font(*style)) + style->m_padding * 2.f;
}
