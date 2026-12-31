#include "ui_dropdown.h"

static int clamp_dropdown_index(int value, int item_count)
{
  if (item_count <= 0)
    return 0;

  if (value < 0)
    return 0;

  if (value >= item_count)
    return item_count - 1;

  return value;
}

static ui_dimension get_dropdown_item_area(ui_dimension button_area, int index)
{
  button_area.m_y += button_area.m_h * static_cast<float>(index + 1);
  return button_area;
}

float ui_dropdown::get_min_width(std::shared_ptr<ui_style> style)
{
  auto font = get_value_font(*style);
  auto widest = 0.f;
  for (int i = 0; m_items && i < m_item_count; ++i)
  {
    auto width = style->measure_text(m_items[i], font);
    if (width > widest)
      widest = width;
  }
  return label_width(*style) + widest + get_row_height(*style) + style->m_padding * 3.f;
}

ui_dropdown::ui_dropdown(const char* name, const char** items, int item_count, int* selected) : ui_field(name)
{
  m_items = items;
  m_item_count = item_count;
  m_selected = selected;
  m_open = false;
  m_pressed = false;
}

bool ui_dropdown::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);

  if (m_selected)
    *m_selected = clamp_dropdown_index(*m_selected, m_item_count);

  set_render_last(m_open);

  return true;
}

void ui_dropdown::input(ui_input& input)
{
  auto style = get_style();

  if (!style || !m_selected)
    return;

  auto button_area = field_area(*style);
  auto in_button = UI_IN_AREA(input.mouse, button_area);
  auto fresh_press = take_fresh_press(input);

  if (!input.mouse.buttons[ui_button_left])
  {
    m_pressed = false;
    return;
  }

  if (m_pressed)
  {
    if (m_open && in_button)
      input.handled = true;

    return;
  }

  // Only react to presses that started on this event; a button held down
  // since a previous event belongs to another control's interaction.
  //
  if (!fresh_press)
    return;

  m_pressed = true;

  if (in_button)
  {
    m_open = !m_open;
    set_render_last(m_open);
    input.handled = true;
    return;
  }

  if (m_open)
  {
    for (auto i = 0; i < m_item_count; i++)
    {
      auto item_area = get_dropdown_item_area(button_area, i);

      if (UI_IN_AREA(input.mouse, item_area))
      {
        *m_selected = i;
        m_open = false;
        set_render_last(false);
        input.handled = true;
        return;
      }
    }

    m_open = false;
    set_render_last(false);
    input.handled = true;
  }
}

void ui_dropdown::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto style = get_style();

  if (!style || !m_selected)
    return;

  auto dim = get_dimensions();
  auto button_area = field_area(*style);
  auto value_font = get_value_font(*style);
  auto selected = clamp_dropdown_index(*m_selected, m_item_count);
  auto selected_text = (m_item_count > 0 && m_items) ? m_items[selected] : "";

  if (button_area.m_x > dim.m_x)
    draw_ptr->draw_text(m_name, dim.m_x, dim.m_y, style->m_text, get_font(*style), dim.m_h);
  draw_ptr->draw_rectangle(button_area, style->m_foreground);
  draw_ptr->draw_text(selected_text, button_area.m_x + style->m_padding, button_area.m_y, style->m_text, value_font, dim.m_h);
  draw_ptr->draw_chevron(ui_dimension(button_area.m_x + button_area.m_w - dim.m_h, dim.m_y, dim.m_h, dim.m_h), m_open, style->m_text);

  if (!m_open || m_item_count <= 0 || !m_items)
    return;

  for (auto i = 0; i < m_item_count; i++)
  {
    auto item_area = get_dropdown_item_area(button_area, i);
    auto color = (i == selected) ? style->m_accent : style->m_background;

    draw_ptr->draw_rectangle(item_area, color);
    draw_ptr->draw_text(m_items[i], item_area.m_x + style->m_padding, item_area.m_y, style->m_text, value_font, item_area.m_h);
  }
}
