#include "ui_edit.h"

#include <cerrno>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace
{
  bool continuation(char c)
  {
    return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
  }

  bool single_line(const std::string& text)
  {
    for (std::size_t i = 0; i < text.size();)
    {
      auto lead = static_cast<unsigned char>(text[i++]);
      if (lead < 0x80)
      {
        if (lead < 0x20 || lead == 0x7f)
          return false;
        continue;
      }

      std::size_t count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
      if (lead < 0xc2 || lead > 0xf4 || count > text.size() - i)
        return false;
      unsigned code = lead & (0x7f >> (count + 1));
      for (std::size_t j = 0; j < count; ++j)
      {
        if (!continuation(text[i]))
          return false;
        code = (code << 6) | (text[i++] & 0x3f);
      }
      if (code < 0xa0 || (count == 2 && code < 0x800) || (count == 3 && code < 0x10000) ||
          (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff || code == 0x2028 || code == 0x2029)
        return false;
    }
    return true;
  }

  std::size_t boundary(const std::string& text, std::size_t offset)
  {
    if (offset >= text.size())
      return text.size();
    while (offset && continuation(text[offset]))
      --offset;
    return offset;
  }

  std::size_t next_char(const std::string& text, std::size_t offset)
  {
    if (offset < text.size())
      ++offset;
    while (offset < text.size() && continuation(text[offset]))
      ++offset;
    return offset;
  }

  bool edit_key(const ui_input& event)
  {
    return !event.text.empty() || (event.ctrl && event.key == 'A') ||
      event.key == ui_key_home || event.key == ui_key_end || event.key == ui_key_left ||
      event.key == ui_key_right || event.key == ui_key_backspace || event.key == ui_key_delete;
  }

  ui_dimension inset(ui_dimension area, float padding)
  {
    area.m_x += padding;
    area.m_w -= padding * 2.f;
    return area;
  }

  void field_background(ui_draw& draw, ui_dimension area, const ui_style& style, bool active, bool invalid = false)
  {
    draw.draw_rectangle(area, style.m_foreground);
    if (active)
      draw.draw_rectangle({area.m_x, area.m_y + area.m_h - 1.f, area.m_w, 1.f}, style.m_accent);
    if (invalid)
      draw.draw_rectangle({area.m_x, area.m_y, 2.f, area.m_h}, style.m_accent);
  }

  bool parse_number(const std::string& text, bool integer, double& result)
  {
    if (text.empty() || text.find_first_not_of(integer ? "+-0123456789" : "+-0123456789.eE") != std::string::npos)
      return false;

    char* end;
    errno = 0;
    if (integer)
    {
      auto number = std::strtol(text.c_str(), &end, 10);
      if (errno == ERANGE || number < INT_MIN || number > INT_MAX)
        return false;
      result = number;
    }
    else
    {
      auto number = std::strtof(text.c_str(), &end);
      // A representable subnormal can also set ERANGE.
      if (!std::isfinite(number) || (errno == ERANGE && (number == 0.f || std::fabs(number) == FLT_MAX)))
        return false;
      result = number;
    }
    return end == text.c_str() + text.size();
  }
}

void ui_edit_line::reset(const std::string& text, bool select_all)
{
  m_cursor = text.size();
  m_anchor = select_all ? 0 : m_cursor;
  m_scroll = 0.f;
}

void ui_edit_line::constrain(const std::string& text)
{
  m_cursor = boundary(text, m_cursor);
  m_anchor = boundary(text, m_anchor);
}

bool ui_edit_line::input(ui_input& event, std::string& text)
{
  if (!edit_key(event))
    return false;

  event.handled = true;
  constrain(text);
  auto first = m_anchor < m_cursor ? m_anchor : m_cursor;
  auto last = m_anchor < m_cursor ? m_cursor : m_anchor;
  if (event.ctrl && event.key == 'A')
  {
    reset(text, true);
    return false;
  }

  switch (event.key)
  {
  case ui_key_home:
    m_cursor = 0;
    break;
  case ui_key_end:
    m_cursor = text.size();
    break;
  case ui_key_left:
    if (!event.shift && first != last)
      m_cursor = first;
    else if (m_cursor)
      m_cursor = boundary(text, m_cursor - 1);
    break;
  case ui_key_right:
    if (!event.shift && first != last)
      m_cursor = last;
    else
      m_cursor = next_char(text, m_cursor);
    break;
  case ui_key_backspace:
  case ui_key_delete:
    if (first == last)
    {
      if (event.key == ui_key_delete)
        last = next_char(text, last);
      else if (first)
        first = boundary(text, first - 1);
    }
    if (first == last)
      return false;
    text.erase(first, last - first);
    m_anchor = m_cursor = first;
    return true;
  default:
    if (!single_line(event.text))
      return false;
    auto changed = text.compare(first, last - first, event.text) != 0;
    if (changed)
      text.replace(first, last - first, event.text);
    m_anchor = m_cursor = first + event.text.size();
    return changed;
  }
  if (!event.shift)
    m_anchor = m_cursor;
  return false;
}

float ui_edit_line::width(const std::string& text, std::size_t end, const ui_style& style, ui_font font)
{
  if (!end)
    return 0.f;
  if (end == text.size())
    return style.measure_text(text.c_str(), font);
  m_prefix.assign(text, 0, end);
  return style.measure_text(m_prefix.c_str(), font);
}

void ui_edit_line::place(const std::string& text, float x, ui_dimension area, const ui_style& style,
  ui_font font, bool extend)
{
  auto target = x - area.m_x + m_scroll;
  std::size_t lo = 0, hi = text.size();
  auto left = 0.f, right = width(text, hi, style, font);
  while (target > left && target < right)
  {
    auto mid = boundary(text, lo + (hi - lo) / 2);
    if (mid == lo)
      mid = next_char(text, lo);
    if (mid == hi)
      break;
    auto position = width(text, mid, style, font);
    if (position < target)
    {
      lo = mid;
      left = position;
    }
    else
    {
      hi = mid;
      right = position;
    }
  }
  m_cursor = target - left < right - target ? lo : hi;
  m_anchor = extend ? boundary(text, m_anchor) : m_cursor;
}

void ui_edit_line::render(ui_draw& draw, const std::string& text, ui_dimension area, const ui_style& style,
  ui_font font, bool focused)
{
  if (area.m_w <= 0.f || area.m_h <= 0.f)
    return;

  draw.push_clip(area);
  auto caret = 0.f;
  if (focused)
  {
    constrain(text);
    caret = width(text, m_cursor, style, font);
    auto room = area.m_w > 1.f ? area.m_w - 1.f : 0.f;
    if (caret < m_scroll)
      m_scroll = caret;
    else if (caret > m_scroll + room)
      m_scroll = caret - room;
    if (m_scroll > 0.f && caret < m_scroll + room)
    {
      auto excess = width(text, text.size(), style, font) - room;
      if (excess < m_scroll)
        m_scroll = excess > 0.f ? excess : 0.f;
    }
    if (m_anchor != m_cursor)
    {
      auto anchor = width(text, m_anchor, style, font);
      auto start = anchor < caret ? anchor : caret;
      draw.draw_rectangle({area.m_x + start - m_scroll, area.m_y, std::fabs(anchor - caret), area.m_h}, style.m_accent);
    }
  }
  else
    m_scroll = 0.f;

  draw.draw_text(text.c_str(), area.m_x - m_scroll, area.m_y, style.m_text, font, area.m_h);
  if (focused)
    draw.draw_rectangle({area.m_x + caret - m_scroll, area.m_y + 1.f, 1.f, area.m_h - 2.f}, style.m_text);
  draw.pop_clip();
}

ui_text_input::ui_text_input(const char* name, std::string* value) : ui_field(name), m_value(value)
{
  set_focusable(value != nullptr);
}

void ui_text_input::set_text(const std::string& value)
{
  if (!m_value || !single_line(value))
    return;
  *m_value = value;
  m_line.reset(value);
  if (m_editing)
    m_original = value;
}

void ui_text_input::begin_edit()
{
  m_editing = true;
  m_original = *m_value;
  m_line.reset(*m_value);
}

void ui_text_input::focus_changed(bool focused)
{
  if (focused)
    begin_edit();
  else
  {
    m_editing = false;
    set_selected(false);
  }
}

void ui_text_input::cancel_input()
{
  m_editing = false;
  set_selected(false);
  ui_object::cancel_input();
}

bool ui_text_input::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  return true;
}

float ui_text_input::get_min_width(std::shared_ptr<ui_style> style)
{
  return label_width(*style) + style->m_padding * 3.f + style->measure_text("00000000", get_value_font(*style));
}

void ui_text_input::input(ui_input& event)
{
  if (!m_value || !get_enabled() || !get_visible())
    return;
  if (event.keyboard())
  {
    if (!m_editing)
      begin_edit();
    if (event.key == ui_key_enter)
    {
      event.handled = true;
      m_original = *m_value;
      notify_enter();
    }
    else if (event.key == ui_key_escape)
    {
      set_selected(false);
      m_line.reset(m_original);
      if (*m_value != m_original)
      {
        event.handled = true;
        *m_value = m_original;
        notify_change();
      }
    }
    else if (m_line.input(event, *m_value))
      notify_change();
    return;
  }

  auto fresh = take_fresh_press(event);
  if (!fresh && !get_selected())
    return;
  auto style = get_style();
  if (!style)
    return;
  auto area = field_area(*style);
  if (fresh)
  {
    if (!(UI_IN_AREA(event.mouse, area)))
      return;
    if (!m_editing)
      begin_edit();
    set_selected(true);
  }
  event.handled = true;
  if (!event.mouse.buttons[ui_button_left])
    set_selected(false);
  else
    m_line.place(*m_value, event.mouse.pos_x, inset(area, style->m_padding), *style, get_value_font(*style), !fresh || event.shift);
}

void ui_text_input::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style || !m_value)
    return;
  auto row = get_dimensions();
  auto box = field_area(*style);
  if (box.m_x > row.m_x)
    draw->draw_text(m_name, row.m_x, row.m_y, style->m_text, get_font(*style), row.m_h);
  field_background(*draw, box, *style, m_editing);
  auto area = inset(box, style->m_padding);
  auto font = get_value_font(*style);
  if (m_value->empty() && !m_placeholder.empty())
  {
    draw->push_clip(area);
    draw->draw_text(m_placeholder.c_str(), area.m_x, area.m_y, style->text_tint(0.6f), font, area.m_h);
    draw->pop_clip();
  }
  m_line.render(*draw, *m_value, area, *style, font, m_editing);
}

ui_number_field::ui_number_field(const char* name, float* values, int* integer, int count, float speed)
  : ui_field(name), m_integer(integer), m_values(values), m_count(count), m_speed(speed)
{
  set_focusable(values || integer);
}

bool ui_number_field::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  return true;
}

double ui_number_field::value(int index) const
{
  return m_integer ? static_cast<double>(*m_integer) : m_values[index];
}

void ui_number_field::assign(double next)
{
  if (!std::isfinite(next))
    return;
  if (m_integer)
  {
    if (next < INT_MIN || next > INT_MAX || next == *m_integer)
      return;
    *m_integer = static_cast<int>(next);
  }
  else
  {
    if (std::fabs(next) > FLT_MAX || static_cast<float>(next) == m_values[m_index])
      return;
    m_values[m_index] = static_cast<float>(next);
  }
  notify_change();
}

void ui_number_field::begin_edit()
{
  char number[32];
  if (m_integer)
    std::snprintf(number, sizeof(number), "%d", *m_integer);
  else
  {
    auto current = m_values[m_index];
    std::snprintf(number, sizeof(number), "%.7g", current);
    if (std::strtof(number, nullptr) != current)
      std::snprintf(number, sizeof(number), "%.*g", std::numeric_limits<float>::max_digits10, current);
  }
  m_text = number;
  m_line.reset(m_text, true);
  m_dirty = m_invalid = false;
  m_mode = mode::editing;
}

void ui_number_field::finish_edit(bool enter)
{
  double next = 0.;
  if (m_dirty && !parse_number(m_text, m_integer != nullptr, next))
  {
    if (enter)
    {
      m_invalid = true;
      m_line.reset(m_text, true);
    }
    else
      m_mode = mode::idle;
    return;
  }
  m_mode = mode::idle;
  if (m_dirty)
    assign(next);
  if (enter)
    notify_enter();
}

void ui_number_field::focus_changed(bool focused)
{
  if (focused)
    return;
  set_selected(false);
  if (m_mode == mode::editing)
    finish_edit(false);
  else
    m_mode = mode::idle;
}

void ui_number_field::cancel_input()
{
  m_mode = mode::idle;
  set_selected(false);
  ui_object::cancel_input();
}

void ui_number_field::keyboard(ui_input& event)
{
  if (event.key == ui_key_escape)
  {
    if (m_mode == mode::idle)
      return;
    event.handled = true;
    auto restore = m_mode == mode::dragging;
    m_mode = mode::idle;
    set_selected(false);
    if (restore)
      assign(m_start_value);
    return;
  }
  if (m_mode == mode::dragging)
    return;
  if (event.key == ui_key_enter)
  {
    event.handled = true;
    set_selected(false);
    if (m_mode == mode::editing)
      finish_edit(true);
    else
      begin_edit();
    return;
  }
  if (m_count > 1 && (event.key == ui_key_up || event.key == ui_key_down))
  {
    event.handled = true;
    set_selected(false);
    if (m_mode == mode::editing)
      finish_edit(false);
    auto direction = event.key == ui_key_up ? -1 : 1;
    m_index = (m_index + direction + m_count) % m_count;
    begin_edit();
    return;
  }
  if (!edit_key(event))
    return;
  if (m_mode != mode::editing)
    begin_edit();
  if (m_line.input(event, m_text))
  {
    m_dirty = true;
    m_invalid = false;
  }
}

ui_dimension ui_number_field::component(ui_dimension area, int index, const ui_style& style) const
{
  auto gap = style.m_padding * 0.5f;
  area.m_w = (area.m_w - (m_count - 1) * gap) / m_count;
  area.m_x += index * (area.m_w + gap);
  return area;
}

float ui_number_field::axis_space(const ui_style& style) const
{
  return m_count > 1 ? style.measure_text("W", get_value_font(style)) + style.m_padding * 0.5f : 0.f;
}

ui_dimension ui_number_field::text_area(ui_dimension area, const ui_style& style) const
{
  area = inset(area, style.m_padding);
  auto axis = axis_space(style);
  area.m_x += axis;
  area.m_w -= axis;
  return area;
}

float ui_number_field::get_min_width(std::shared_ptr<ui_style> style)
{
  auto padding = style->m_padding * 2.f + axis_space(*style);
  auto width = style->measure_text(m_count > 1 ? "-0.0" : "-0000000", get_value_font(*style));
  return label_width(*style) + style->m_padding + m_count * (width + padding) + (m_count - 1) * style->m_padding * 0.5f;
}

void ui_number_field::input(ui_input& event)
{
  if ((!m_integer && !m_values) || !get_enabled() || !get_visible())
    return;
  if (event.keyboard())
  {
    keyboard(event);
    return;
  }

  auto fresh = take_fresh_press(event);
  if (!fresh && !get_selected())
    return;
  auto style = get_style();
  if (!style)
    return;
  auto area = field_area(*style);
  auto x = event.mouse.pos_x;
  if (fresh)
  {
    for (int i = 0; i < m_count; ++i)
    {
      auto box = component(area, i, *style);
      if (!(UI_IN_AREA(event.mouse, box)))
        continue;
      event.handled = true;
      set_selected(true);
      if (m_mode == mode::editing && i == m_index)
      {
        m_line.place(m_text, x, text_area(box, *style), *style, get_value_font(*style), event.shift);
        return;
      }
      if (m_mode == mode::editing)
        finish_edit(false);
      m_mode = mode::pressed;
      m_index = i;
      m_start_x = x;
      m_start_value = value(i);
      return;
    }
    return;
  }

  event.handled = true;
  if (!event.mouse.buttons[ui_button_left])
  {
    set_selected(false);
    if (m_mode == mode::pressed)
      begin_edit();
    else if (m_mode == mode::dragging)
      m_mode = mode::idle;
    return;
  }
  auto motion = static_cast<double>(x) - m_start_x;
  if (m_mode == mode::pressed && std::fabs(motion) >= 2.)
  {
    if (m_speed != 0.f)
      m_mode = mode::dragging;
    else
    {
      begin_edit();
      auto box = component(area, m_index, *style);
      m_line.place(m_text, m_start_x, text_area(box, *style), *style, get_value_font(*style), false);
    }
  }
  if (m_mode == mode::dragging)
  {
    auto change = motion * m_speed;
    assign(m_start_value + (m_integer ? std::round(change) : change));
  }
  else if (m_mode == mode::editing)
    m_line.place(m_text, x, text_area(component(area, m_index, *style), *style), *style, get_value_font(*style), true);
}

void ui_number_field::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style || (!m_integer && !m_values))
    return;
  auto row = get_dimensions();
  auto area = field_area(*style);
  if (area.m_x > row.m_x)
    draw->draw_text(m_name, row.m_x, row.m_y, style->m_text, get_font(*style), row.m_h);

  auto font = get_value_font(*style);
  auto first = component(area, 0, *style);
  auto content = text_area(first, *style);
  static const char* axes[] = {"X", "Y", "Z", "W"};
  for (int i = 0; i < m_count; ++i)
  {
    auto box = component(area, i, *style);
    if (box.m_w <= 0.f)
      continue;
    auto active = i == m_index && (get_focused() || m_mode != mode::idle);
    auto editing = i == m_index && m_mode == mode::editing;
    field_background(*draw, box, *style, active, editing && m_invalid);
    auto text = content;
    text.m_x += box.m_x - first.m_x;
    if (m_count > 1)
    {
      draw->push_clip(box);
      draw->draw_text(axes[i], box.m_x + style->m_padding, box.m_y,
        active ? style->m_accent : style->text_tint(0.6f), font, box.m_h);
      draw->pop_clip();
    }
    if (editing)
      m_line.render(*draw, m_text, text, *style, font, true);
    else
    {
      char number[32];
      if (m_integer)
        std::snprintf(number, sizeof(number), "%d", *m_integer);
      else
        std::snprintf(number, sizeof(number), "%.7g", m_values[i]);
      draw->push_clip(text);
      draw->draw_text(number, text.m_x, text.m_y, style->m_text, font, text.m_h);
      draw->pop_clip();
    }
  }
}
