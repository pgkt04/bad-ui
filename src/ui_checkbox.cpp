#include "ui_checkbox.h"

ui_checkbox::ui_checkbox(const char* name, bool* checked)
{
  m_name = name;
  m_checked = checked;
  set_focusable(m_checked != nullptr);
}

void ui_checkbox::focus_changed(bool focused)
{
  if (!focused)
    set_selected(false);
}

void ui_checkbox::cancel_input()
{
  ui_object::cancel_input();
  set_selected(false);
}

void ui_checkbox::toggle()
{
  *m_checked = !*m_checked;
  notify_change();
}

bool ui_checkbox::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);
  return true;
}

void ui_checkbox::input(ui_input& input)
{
  auto style = get_style();
  if (!style || !m_checked || !get_enabled() || !get_visible())
    return;

  if (input.keyboard())
  {
    if (input.key == ui_key_enter || input.key == ui_key_space)
    {
      input.handled = true;
      if (!get_selected())
      {
        toggle();
        if (input.key == ui_key_enter)
          notify_enter();
      }
    }
    else if (input.key == ui_key_escape && get_selected())
    {
      set_selected(false);
      input.handled = true;
    }
    return;
  }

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
      input.handled = true;
      if (UI_IN_AREA(input.mouse, box_area))
        toggle();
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

  auto dim = get_dimensions();
  draw_ptr->push_clip(dim);
  dim.m_w = dim.m_h;
  auto checked = m_checked && *m_checked;
  draw_ptr->draw_rectangle(dim, checked ? style->m_accent : style->m_foreground);
  if (checked)
  {
    auto x = dim.m_x, y = dim.m_y, s = dim.m_h;
    draw_ptr->draw_line(x + s * .2f, y + s * .5f, x + s * .42f, y + s * .72f, style->m_text);
    draw_ptr->draw_line(x + s * .42f, y + s * .72f, x + s * .8f, y + s * .28f, style->m_text);
  }
  draw_ptr->draw_text(m_name, dim.m_x + dim.m_w + style->m_padding,
    dim.m_y, style->m_text, get_font(*style), dim.m_h);
  draw_ptr->pop_clip();
}

float ui_checkbox::get_min_width(std::shared_ptr<ui_style> style)
{
  return get_row_height(*style) + style->measure_text(m_name, get_font(*style)) + style->m_padding * 2.f;
}
