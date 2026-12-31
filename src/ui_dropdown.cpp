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
  set_focusable(m_selected && m_items && m_item_count > 0);
}

void ui_dropdown::focus_changed(bool focused)
{
  if (!focused)
  {
    m_pressed = false;
    set_open(false);
  }
}

void ui_dropdown::cancel_input()
{
  ui_object::cancel_input();
  m_pressed = false;
  set_open(false);
}

void ui_dropdown::set_open(bool open)
{
  m_open = open;
  set_render_last(open);
  if (open)
    m_highlight = clamp_dropdown_index(*m_selected, m_item_count);
}

bool ui_dropdown::popup_hit(const ui_mouse& mouse) const
{
  if (!m_open)
    return false;
  auto popup = field_area(*get_style());
  popup.m_y += popup.m_h;
  popup.m_h *= m_item_count;
  return UI_IN_AREA(mouse, popup);
}

void ui_dropdown::choose(int index)
{
  if (index != *m_selected)
  {
    *m_selected = index;
    notify_change();
  }
}

bool ui_dropdown::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);

  if (m_selected)
    *m_selected = clamp_dropdown_index(*m_selected, m_item_count);

  return true;
}

void ui_dropdown::input(ui_input& input)
{
  auto style = get_style();
  if (!style || !m_selected || !m_items || m_item_count <= 0 || !get_enabled() || !get_visible())
    return;

  if (input.keyboard())
  {
    auto next = m_open ? m_highlight : clamp_dropdown_index(*m_selected, m_item_count);
    switch (input.key)
    {
    case ui_key_enter:
    case ui_key_space:
      input.handled = true;
      if (!m_open)
        set_open(true);
      else
      {
        set_open(false);
        choose(m_highlight);
        notify_enter();
      }
      return;
    case ui_key_escape:
      if (m_open)
      {
        set_open(false);
        input.handled = true;
      }
      return;
    case ui_key_home: next = 0; break;
    case ui_key_end: next = m_item_count - 1; break;
    case ui_key_up:
    case ui_key_left: --next; break;
    case ui_key_down:
    case ui_key_right: ++next; break;
    default: return;
    }
    input.handled = true;
    next = clamp_dropdown_index(next, m_item_count);
    if (m_open)
      m_highlight = next;
    else
      choose(next);
    return;
  }

  auto fresh_press = take_fresh_press(input);
  if (!input.mouse.buttons[ui_button_left])
    m_pressed = false;
  if (m_pressed)
  {
    input.handled = true;
    return;
  }
  if (!fresh_press)
    return;

  auto button = field_area(*style);
  auto in_button = UI_IN_AREA(input.mouse, button);
  if (!in_button && !m_open)
    return;

  input.handled = m_pressed = true;
  if (in_button)
  {
    set_open(!m_open);
    return;
  }

  auto in_popup = popup_hit(input.mouse);
  set_open(false);
  if (in_popup)
  {
    auto index = static_cast<int>((input.mouse.pos_y - button.m_y - button.m_h) / button.m_h);
    choose(clamp_dropdown_index(index, m_item_count));
    notify_enter();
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
  draw_ptr->push_clip(button_area);
  draw_ptr->draw_rectangle(button_area, style->m_foreground);
  auto text_area = button_area;
  text_area.m_w -= dim.m_h;
  draw_ptr->push_clip(text_area);
  draw_ptr->draw_text(selected_text, button_area.m_x + style->m_padding, button_area.m_y, style->m_text, value_font, dim.m_h);
  draw_ptr->pop_clip();
  draw_ptr->draw_chevron(ui_dimension(button_area.m_x + button_area.m_w - dim.m_h, dim.m_y, dim.m_h, dim.m_h), m_open, style->m_text);
  draw_ptr->pop_clip();

  if (!m_open || m_item_count <= 0 || !m_items)
    return;

  auto popup = get_dropdown_item_area(button_area, 0);
  popup.m_h *= m_item_count;
  draw_ptr->push_clip(popup);
  for (auto i = 0; i < m_item_count; i++)
  {
    auto item_area = get_dropdown_item_area(button_area, i);
    auto color = (i == m_highlight) ? style->m_accent : style->m_background;

    draw_ptr->draw_rectangle(item_area, color);
    draw_ptr->draw_text(m_items[i], item_area.m_x + style->m_padding, item_area.m_y, style->m_text, value_font, item_area.m_h);
  }
  draw_ptr->pop_clip();
}
