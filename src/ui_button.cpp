#include "ui_button.h"

static ui_dimension get_button_area(ui_dimension dimension, const ui_style& style)
{
  dimension.m_w -= style.m_padding;
  return dimension;
}

ui_button::ui_button(const char* name, std::function<void()> callback)
{
  m_name = name;
  m_callback = std::move(callback);
  m_pressed = false;
  set_focusable(true);
}

void ui_button::focus_changed(bool focused)
{
  if (!focused)
    m_pressed = false;
}

void ui_button::cancel_input()
{
  ui_object::cancel_input();
  m_pressed = false;
}

void ui_button::activate()
{
  if (m_callback)
    m_callback();
  notify_enter();
}

bool ui_button::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);
  return true;
}

void ui_button::input(ui_input& input)
{
  auto style = get_style();

  if (!style || !get_enabled() || !get_visible())
    return;

  if (input.keyboard())
  {
    if (input.key == ui_key_enter || input.key == ui_key_space)
    {
      input.handled = true;
      if (!m_pressed)
        activate();
    }
    else if (input.key == ui_key_escape && m_pressed)
    {
      m_pressed = false;
      input.handled = true;
    }
    return;
  }

  auto button_area = get_button_area(get_dimensions(), *style);
  auto in_button = UI_IN_AREA(input.mouse, button_area);
  auto fresh_press = take_fresh_press(input);

  if (!input.mouse.buttons[ui_button_left])
  {
    if (m_pressed)
    {
      m_pressed = false;
      input.handled = true;
      if (in_button)
        activate();
    }
    return;
  }

  if (m_pressed)
  {
    input.handled = true;
    return;
  }

  if (fresh_press && in_button)
  {
    m_pressed = true;
    input.handled = true;
  }
}

void ui_button::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto style = get_style();

  if (!style)
    return;

  auto button_area = get_button_area(get_dimensions(), *style);
  auto font = get_font(*style);
  auto text_width = draw_ptr->measure_text(m_name, font);
  auto text_x = button_area.m_x + (button_area.m_w - text_width) * 0.5f;

  if (text_x < button_area.m_x + style->m_padding)
    text_x = button_area.m_x + style->m_padding;

  draw_ptr->push_clip(button_area);
  draw_ptr->draw_rectangle(button_area, m_pressed ? style->m_accent : style->m_foreground);
  draw_ptr->draw_text(m_name, text_x, button_area.m_y, style->m_text, font, button_area.m_h);
  draw_ptr->pop_clip();
}

float ui_button::get_min_width(std::shared_ptr<ui_style> style)
{
  return style->measure_text(m_name, get_font(*style)) + style->m_padding * 3.f;
}
