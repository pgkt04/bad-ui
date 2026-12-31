#include "ui_misc.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

static const char* key_name(int key, char (&label)[16])
{
  switch (key)
  {
  case ui_key_none: return "Unbound";
  case ui_key_backspace: return "Backspace";
  case ui_key_tab: return "Tab";
  case ui_key_enter: return "Enter";
  case ui_key_shift: return "Shift";
  case ui_key_ctrl: return "Ctrl";
  case ui_key_alt: return "Alt";
  case ui_key_escape: return "Escape";
  case ui_key_space: return "Space";
  case ui_key_page_up: return "Page Up";
  case ui_key_page_down: return "Page Down";
  case ui_key_end: return "End";
  case ui_key_home: return "Home";
  case ui_key_left: return "Left";
  case ui_key_up: return "Up";
  case ui_key_right: return "Right";
  case ui_key_down: return "Down";
  case ui_key_insert: return "Insert";
  case ui_key_delete: return "Delete";
  }
  if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))
  {
    label[0] = static_cast<char>(key);
    label[1] = '\0';
  }
  else if (key >= ui_key_f1 && key <= ui_key_f12)
    std::snprintf(label, sizeof(label), "F%d", key - ui_key_f1 + 1);
  else
    std::snprintf(label, sizeof(label), "VK 0x%02X", static_cast<unsigned>(key));
  return label;
}

ui_keybind::ui_keybind(const char* name, int* key) : ui_field(name), m_key(key)
{
  set_focusable(m_key != nullptr);
}

bool ui_keybind::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  return true;
}

void ui_keybind::focus_changed(bool focused)
{
  if (!focused)
  {
    set_selected(false);
    m_capturing = false;
  }
}

void ui_keybind::cancel_input()
{
  ui_object::cancel_input();
  set_selected(false);
  m_capturing = false;
}

void ui_keybind::bind(int key)
{
  m_capturing = false;
  if (*m_key != key)
  {
    *m_key = key;
    notify_change();
  }
  notify_enter();
}

void ui_keybind::input(ui_input& input)
{
  auto style = get_style();
  if (!style || !m_key || !get_enabled() || !get_visible())
    return;

  if (input.keyboard())
  {
    if (input.key == ui_key_delete || input.key == ui_key_backspace)
    {
      input.handled = true;
      bind(ui_key_none);
    }
    else if (m_capturing)
    {
      input.handled = true;
      if (input.key == ui_key_escape)
        m_capturing = false;
      else if (input.key != ui_key_none)
        bind(input.key);
    }
    else if (input.key == ui_key_enter || input.key == ui_key_space)
      input.handled = m_capturing = true;
    return;
  }

  if (take_fresh_press(input))
  {
    auto field = field_area(*style);
    auto inside = UI_IN_AREA(input.mouse, field);
    set_selected(inside);
    m_capturing = inside && !m_capturing;
  }
  if (!input.mouse.buttons[ui_button_left])
    set_selected(false);
  if (get_selected())
    input.handled = true;
}

void ui_keybind::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style)
    return;
  auto dim = get_dimensions();
  auto field = field_area(*style);
  if (field.m_x > dim.m_x)
    draw->draw_text(m_name, dim.m_x, dim.m_y, style->m_text, get_font(*style), dim.m_h);
  char label[16];
  auto text = m_capturing ? "Press a key" : key_name(m_key ? *m_key : ui_key_none, label);
  draw->push_clip(field);
  draw->draw_rectangle(field, m_capturing ? style->m_accent : style->m_foreground);
  draw->draw_text(text, field.m_x + style->m_padding, field.m_y, style->m_text, get_value_font(*style), field.m_h);
  draw->pop_clip();
}

float ui_keybind::get_min_width(std::shared_ptr<ui_style> style)
{
  return label_width(*style) + style->measure_text("Press a key", get_value_font(*style)) + style->m_padding * 3.f;
}

ui_progress::ui_progress(const char* name, const float* value, float maximum)
  : ui_field(name), m_value(value), m_maximum(maximum)
{
}

bool ui_progress::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  return true;
}

void ui_progress::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style)
    return;
  auto dim = get_dimensions();
  auto field = field_area(*style);
  if (field.m_x > dim.m_x)
    draw->draw_text(m_name, dim.m_x, dim.m_y, style->m_text, get_font(*style), dim.m_h);

  draw->push_clip(field);
  draw->draw_rectangle(field, style->m_foreground);
  char value[48] = "--";
  if (m_value && std::isfinite(*m_value) && std::isfinite(m_maximum) && m_maximum > 0.f)
  {
    if (*m_value > 0.f)
    {
      auto fill = field;
      if (*m_value < m_maximum)
        fill.m_w *= *m_value / m_maximum;
      draw->draw_rectangle(fill, style->m_accent);
    }
    std::snprintf(value, sizeof(value), "%.4g / %.4g", *m_value, m_maximum);
  }
  auto font = get_value_font(*style);
  auto indent = (field.m_w - draw->measure_text(value, font)) * .5f;
  draw->draw_text(value, field.m_x + (indent > 0.f ? indent : 0.f), field.m_y, style->m_text, font, field.m_h);
  draw->pop_clip();
}

float ui_progress::get_min_width(std::shared_ptr<ui_style> style)
{
  return label_width(*style) + style->measure_text("0.0001 / 0.0001", get_value_font(*style)) + style->m_padding * 3.f;
}

static const float scroll_width = 6.f;

static ui_dimension memory_body(ui_dimension area, float height)
{
  area.m_y += height;
  area.m_h -= 2.f * height;
  return area;
}

static ui_dimension memory_track(ui_dimension body)
{
  body.m_x += body.m_w - scroll_width;
  body.m_w = scroll_width;
  return body;
}

static int offset_digits(std::size_t size)
{
  return size && size - 1 > 0xffffffffu ? 16 : 8;
}

ui_memory_view::ui_memory_view(const void* data, std::size_t size, int rows)
  : m_rows(rows > 0 ? rows : 1)
{
  m_font_role = &ui_style::m_value_font;
  set_buffer(data, size);
}

void ui_memory_view::set_buffer(const void* data, std::size_t size)
{
  m_data = static_cast<const unsigned char*>(data);
  if (!data)
    size = 0;
  if (size == m_size)
    return;
  m_size = size;
  set_focusable(m_size != 0);
  m_dragging = false;
  if (!m_size)
    cancel_input();
  select(m_offset);
  invalidate_layout();
}

std::size_t ui_memory_view::row_count() const
{
  return m_size ? (m_size - 1) / m_columns + 1 : 0;
}

std::size_t ui_memory_view::last_top() const
{
  auto count = row_count();
  return count > m_rows ? count - m_rows : 0;
}

void ui_memory_view::select(std::size_t offset)
{
  m_offset = offset < m_size ? offset : m_size ? m_size - 1 : 0;
  auto row = m_offset / m_columns;
  if (row < m_first)
    m_first = row;
  else if (row - m_first >= m_rows)
    m_first = row - m_rows + 1;
  auto last = last_top();
  if (m_first > last)
    m_first = last;
  m_partial = 0.f;
}

void ui_memory_view::choose(std::size_t offset)
{
  auto previous = m_offset;
  select(offset);
  if (previous != m_offset)
    notify_change();
}

float ui_memory_view::get_row_height(const ui_style& style) const
{
  return static_cast<float>(m_rows + 2) * ui_object::get_row_height(style);
}

float ui_memory_view::get_min_width(std::shared_ptr<ui_style> style)
{
  auto font = get_font(*style);
  return style->measure_text("u8 255   i16 -32768   i32 -2147483648   f32 -3.40282347e+38", font) + style->m_padding * 3.f;
}

bool ui_memory_view::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  auto pad = style->m_padding;
  auto key = style->layout_key();
  if (layout_dirty() || key != m_metrics_key)
  {
    m_metrics_key = key;
    layout_clean();
    auto font = get_font(*style);
    m_height = ui_object::get_row_height(*style);
    auto glyph = std::ceil(style->measure_text("D", font));
    auto digit = std::ceil(style->measure_text("0", font));
    if (digit > glyph)
      glyph = digit;
    m_gutter = std::ceil(style->measure_text("0x", font)) + glyph * offset_digits(m_size) + 2.f * pad;
    m_hex = 2.f * glyph + pad;
    m_ascii = std::ceil(style->measure_text("W", font)) + 1.f;
    m_partial = 0.f;
  }
  auto available = get_dimensions().m_w - m_gutter - 3.f * pad - scroll_width;
  std::size_t columns = 1;
  while (columns < 16 && (columns * 2) * (m_hex + m_ascii) <= available)
    columns *= 2;
  if (m_columns != columns)
  {
    m_columns = columns;
    select(m_offset);
  }
  return true;
}

void ui_memory_view::focus_changed(bool focused)
{
  if (!focused)
  {
    set_selected(false);
    m_dragging = false;
  }
}

void ui_memory_view::cancel_input()
{
  ui_object::cancel_input();
  set_selected(false);
  m_dragging = false;
}

void ui_memory_view::key_input(ui_input& input)
{
  std::size_t step = 0;
  bool back = false;
  switch (input.key)
  {
  case ui_key_enter:
    input.handled = true;
    notify_enter();
    return;
  case ui_key_left: back = true; step = 1; break;
  case ui_key_right: step = 1; break;
  case ui_key_up: back = true; step = m_columns; break;
  case ui_key_down: step = m_columns; break;
  case ui_key_page_up: back = true; step = m_columns * m_rows; break;
  case ui_key_page_down: step = m_columns * m_rows; break;
  case ui_key_home: back = true; step = m_size; break;
  case ui_key_end: step = m_size; break;
  default: return;
  }
  input.handled = true;
  if (back)
    choose(step < m_offset ? m_offset - step : 0);
  else
    choose(step < m_size - m_offset ? m_offset + step : m_size - 1);
}

void ui_memory_view::scroll(float delta)
{
  // Keep the top row integral: scrolling above 2^24 rows must still move by one byte row.
  auto pixels = static_cast<double>(m_partial) - delta;
  auto rows = std::floor(pixels / m_height);
  auto last = last_top();
  if (rows < 0. && -rows > m_first)
  {
    m_first = 0;
    m_partial = 0.f;
  }
  else if (rows >= 0. && rows >= last - m_first)
  {
    m_first = last;
    m_partial = 0.f;
  }
  else
  {
    if (rows < 0.)
      m_first -= static_cast<std::size_t>(-rows);
    else
      m_first += static_cast<std::size_t>(rows);
    m_partial = static_cast<float>(pixels - rows * m_height);
  }
}

ui_dimension ui_memory_view::thumb(ui_dimension track) const
{
  auto length = track.m_h * m_rows / row_count();
  auto minimum = m_rows == 1 ? m_height * .5f : m_height;
  if (length < minimum)
    length = minimum;
  auto fraction = (static_cast<double>(m_first) + m_partial / m_height) / last_top();
  track.m_y += static_cast<float>(fraction * (track.m_h - length));
  track.m_h = length;
  return track;
}

void ui_memory_view::input(ui_input& input)
{
  auto style = get_style();
  if (!style || !m_size || !get_enabled() || !get_visible())
    return;
  if (input.keyboard())
  {
    key_input(input);
    return;
  }

  auto fresh = take_fresh_press(input);
  if (!input.mouse.buttons[ui_button_left])
  {
    set_selected(false);
    m_dragging = false;
  }
  if (get_selected())
  {
    input.handled = true;
    return;
  }
  if (!fresh && !m_dragging && !input.mouse.wheel_delta)
    return;

  auto area = get_dimensions();
  area.m_w -= style->m_padding;
  auto body = memory_body(area, m_height);
  auto track = memory_track(body);
  if (input.mouse.wheel_delta && UI_IN_AREA(input.mouse, area))
  {
    auto first = m_first;
    auto partial = m_partial;
    scroll(input.mouse.wheel_delta);
    if (first != m_first || partial != m_partial)
      input.handled = true;
    return;
  }

  if (last_top() && (m_dragging || (fresh && UI_IN_AREA(input.mouse, track))))
  {
    auto handle = thumb(track);
    input.handled = true;
    if (!m_dragging)
    {
      m_dragging = true;
      if (UI_IN_AREA(input.mouse, handle))
      {
        m_drag_offset = input.mouse.pos_y - handle.m_y;
        return;
      }
      m_drag_offset = handle.m_h * .5f;
    }
    auto range = track.m_h - handle.m_h;
    if (range > 0.f)
    {
      auto y = input.mouse.pos_y - m_drag_offset - track.m_y;
      auto fraction = static_cast<double>(y) / range;
      m_first = y <= 0.f ? 0 : y >= range ? last_top() : static_cast<std::size_t>(last_top() * fraction);
      m_partial = 0.f;
    }
    return;
  }

  if (!fresh || !(UI_IN_AREA(input.mouse, body)))
    return;
  auto x = input.mouse.pos_x - area.m_x - m_gutter;
  auto ascii = m_hex * m_columns + style->m_padding;
  auto cell = x >= ascii ? (x - ascii) / m_ascii : x / m_hex;
  if (cell < 0.f || cell >= m_columns)
    return;
  auto row = static_cast<std::size_t>((input.mouse.pos_y - body.m_y + m_partial) / m_height);
  if (row >= row_count() - m_first)
    return;
  auto start = (m_first + row) * m_columns;
  auto column = static_cast<std::size_t>(cell);
  if (column < m_size - start)
  {
    set_selected(true);
    input.handled = true;
    choose(start + column);
  }
}

static void draw_offset(ui_draw& draw, std::size_t offset, int digits, float x, float y, ui_color color, ui_font font, float height)
{
  char label[20];
  std::snprintf(label, sizeof(label), "0x%0*llX", digits, static_cast<unsigned long long>(offset));
  draw.draw_text(label, x, y, color, font, height);
}

static void draw_byte(ui_draw& draw, unsigned char byte, float x, float y, ui_color color, ui_font font, float height)
{
  static const char digits[] = "0123456789ABCDEF";
  char text[] = {digits[byte >> 4], digits[byte & 15], '\0'};
  draw.draw_text(text, x, y, color, font, height);
}

static void read_values(const unsigned char* data, std::size_t available, char (&text)[96])
{
  char short_text[8] = "--", integer_text[16] = "--", float_text[24] = "--";
  std::int16_t small;
  std::int32_t integer;
  float real;
  if (available >= sizeof(small))
  {
    std::memcpy(&small, data, sizeof(small));
    std::snprintf(short_text, sizeof(short_text), "%d", static_cast<int>(small));
  }
  if (available >= sizeof(integer))
  {
    std::memcpy(&integer, data, sizeof(integer));
    std::snprintf(integer_text, sizeof(integer_text), "%d", static_cast<int>(integer));
  }
  if (available >= sizeof(real))
  {
    std::memcpy(&real, data, sizeof(real));
    std::snprintf(float_text, sizeof(float_text), "%.9g", real);
  }
  std::snprintf(text, sizeof(text), "u8 %u   i16 %s   i32 %s   f32 %s", static_cast<unsigned>(*data), short_text, integer_text, float_text);
}

void ui_memory_view::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style)
    return;
  auto font = get_font(*style);
  auto area = get_dimensions();
  auto pad = style->m_padding;
  area.m_w -= pad;
  auto body = memory_body(area, m_height);
  auto heading = ui_dimension(area.m_x, area.m_y, area.m_w, m_height);
  draw->push_clip(area);
  draw->draw_rectangle(area, style->m_background);
  draw->draw_rectangle(heading, style->m_foreground);
  if (!m_size)
  {
    draw->draw_text("No bytes", area.m_x + pad, area.m_y, style->m_text, font, m_height);
    draw->pop_clip();
    return;
  }

  auto digits = offset_digits(m_size);
  auto hex = area.m_x + m_gutter;
  auto ascii = hex + m_hex * m_columns + pad;
  auto muted = style->text_tint(.72f);
  draw_offset(*draw, m_offset, digits, area.m_x + pad, area.m_y, style->m_accent, font, m_height);
  for (std::size_t column = 0; column < m_columns; ++column)
    draw_byte(*draw, static_cast<unsigned char>(column), hex + column * m_hex + pad * .5f, area.m_y, muted, font, m_height);
  draw->draw_text("ASCII", ascii, area.m_y, muted, font, m_height);

  draw->push_clip(body);
  ui_dimension clip;
  draw->get_clip(clip);
  auto top = body.m_y - m_partial;
  auto count = row_count() - m_first;
  for (std::size_t i = 0; i < count && i <= m_rows; ++i)
  {
    auto y = top + i * m_height;
    if (y >= clip.m_y + clip.m_h)
      break;
    if (y + m_height <= clip.m_y)
      continue;
    auto start = (m_first + i) * m_columns;
    draw_offset(*draw, start, digits, area.m_x + pad, y, muted, font, m_height);
    for (std::size_t j = 0; j < m_columns && j < m_size - start; ++j)
    {
      auto byte = m_data[start + j];
      auto hx = hex + j * m_hex;
      auto ax = ascii + j * m_ascii;
      if (start + j == m_offset)
      {
        draw->draw_rectangle(ui_dimension(hx, y, m_hex, m_height), style->m_accent);
        draw->draw_rectangle(ui_dimension(ax, y, m_ascii, m_height), style->m_accent);
      }
      draw_byte(*draw, byte, hx + pad * .5f, y, style->m_text, font, m_height);
      char text[] = {static_cast<char>(byte >= 32 && byte < 127 ? byte : '.'), '\0'};
      draw->draw_text(text, ax, y, style->m_text, font, m_height);
    }
  }
  if (last_top())
  {
    auto track = memory_track(body);
    draw->draw_rectangle(track, style->m_foreground);
    draw->draw_rectangle(thumb(track), style->m_accent);
  }
  draw->pop_clip();

  char values[96];
  read_values(m_data + m_offset, m_size - m_offset, values);
  heading.m_y = body.m_y + body.m_h;
  draw->draw_rectangle(heading, style->m_foreground);
  draw->draw_text(values, area.m_x + pad, heading.m_y, style->m_text, font, m_height);
  draw->pop_clip();
}
