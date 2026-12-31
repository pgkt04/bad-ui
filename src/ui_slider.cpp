#include "ui_slider.h"

#include <cmath>
#include <cstdio>
#include <utility>

ui_slider::ui_slider(const char* name, float* value, bool show_value)
  : ui_slider(name, value, 0.f, 1.f, show_value) {}

ui_slider::ui_slider(const char* name, float* value, float low, float high, bool show_value)
  : ui_slider(name, value, nullptr, low, high, show_value) {}

ui_slider::ui_slider(const char* name, int* value, int low, int high, bool show_value)
  : ui_slider(name, nullptr, value, low, high, show_value) {}

ui_slider::ui_slider(const char* name, float* real, int* integer, double low, double high, bool show_value)
  : ui_field(name), m_float(real), m_integer(integer), m_low(low), m_high(high), m_show_value(show_value)
{
  set_focusable(real || integer);
  if (!std::isfinite(m_low))
    m_low = 0.;
  if (!std::isfinite(m_high))
    m_high = m_low;
  if (m_high < m_low)
    std::swap(m_low, m_high);
  if (m_show_value)
  {
    format(m_labels[0], m_low);
    format(m_labels[1], m_high);
  }
}

double ui_slider::value() const
{
  double current = m_integer ? static_cast<double>(*m_integer) : *m_float;
  if (!(current >= m_low))
    return m_low;
  return current > m_high ? m_high : current;
}

void ui_slider::assign(double next)
{
  if (!std::isfinite(next))
    return;
  if (next < m_low)
    next = m_low;
  if (next > m_high)
    next = m_high;
  if (m_integer)
  {
    auto number = static_cast<int>(std::round(next));
    if (*m_integer == number)
      return;
    *m_integer = number;
  }
  else
  {
    auto number = static_cast<float>(next);
    if (*m_float == number)
      return;
    *m_float = number;
  }
  notify_change();
}

void ui_slider::format(char (&label)[32], double number) const
{
  if (m_integer)
    std::snprintf(label, sizeof(label), "%d", static_cast<int>(number));
  else
  {
    auto span = m_high - m_low;
    if (span == 0.)
      std::snprintf(label, sizeof(label), "%.7g", number);
    else if (span < 0.0001 || m_low <= -1e7 || m_high >= 1e7)
      std::snprintf(label, sizeof(label), "%.8e", number);
    else
    {
      auto decimals = 2;
      while (span < 1. && decimals < 6)
      {
        span *= 10.;
        ++decimals;
      }
      std::snprintf(label, sizeof(label), "%.*f", decimals, number);
    }
  }
}

float ui_slider::value_space(const ui_style& style) const
{
  if (!m_show_value)
    return 0.f;
  auto font = get_value_font(style);
  auto low = style.measure_text(m_labels[0], font);
  auto high = style.measure_text(m_labels[1], font);
  return (low > high ? low : high) + style.m_padding;
}

float ui_slider::get_row_height(const ui_style& style) const
{
  return m_show_value ? ui_field::get_row_height(style) : ui_object::get_row_height(style);
}

float ui_slider::get_min_width(std::shared_ptr<ui_style> style)
{
  return label_width(*style) + value_space(*style) + style->m_padding + 24.f;
}

bool ui_slider::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  return true;
}

void ui_slider::focus_changed(bool focused)
{
  if (!focused)
    set_selected(false);
}

void ui_slider::cancel_input()
{
  set_selected(false);
  ui_object::cancel_input();
}

void ui_slider::input(ui_input& event)
{
  if ((!m_integer && !m_float) || !get_enabled() || !get_visible())
    return;
  if (event.keyboard())
  {
    int direction;
    switch (event.key)
    {
    case ui_key_home:
      event.handled = true;
      assign(m_low);
      return;
    case ui_key_end:
      event.handled = true;
      assign(m_high);
      return;
    case ui_key_enter:
      event.handled = true;
      notify_enter();
      return;
    case ui_key_left:
    case ui_key_down: direction = -1; break;
    case ui_key_right:
    case ui_key_up: direction = 1; break;
    case ui_key_page_down: direction = -10; break;
    case ui_key_page_up: direction = 10; break;
    default: return;
    }
    event.handled = true;
    auto current = value();
    auto step = m_integer ? 1. : (m_high - m_low) / 100.;
    auto next = current + direction * step;
    if (m_float && next > m_low && next < m_high && static_cast<float>(next) == current)
      next = std::nextafter(static_cast<float>(current), static_cast<float>(direction < 0 ? m_low : m_high));
    assign(next);
    return;
  }

  auto fresh = take_fresh_press(event);
  if (!fresh && !get_selected())
    return;
  if (!event.mouse.buttons[ui_button_left])
  {
    set_selected(false);
    event.handled = true;
    return;
  }
  auto style = get_style();
  if (!style)
    return;
  auto track = field_area(*style, value_space(*style));
  if (fresh && !(UI_IN_AREA(event.mouse, track)))
    return;
  set_selected(true);
  event.handled = true;
  if (track.m_w > 0.f)
  {
    auto ratio = (static_cast<double>(event.mouse.pos_x) - track.m_x) / track.m_w;
    assign(ratio <= 0. ? m_low : ratio >= 1. ? m_high : m_low + ratio * (m_high - m_low));
  }
}

void ui_slider::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style || (!m_integer && !m_float))
    return;

  auto row = get_dimensions();
  auto track = field_area(*style, value_space(*style));
  auto current = value();
  auto ratio = m_low == m_high ? 0.f : static_cast<float>((current - m_low) / (m_high - m_low));
  auto center = track.m_y + track.m_h * 0.5f;
  auto fill = track.m_w * ratio;
  if (fill < track.m_w)
    draw->draw_rectangle({track.m_x + fill, center - 1.f, track.m_w - fill, 2.f}, style->m_foreground);
  if (fill > 0.f)
    draw->draw_rectangle({track.m_x, center - 2.f, fill, 4.f}, style->m_accent);

  auto tick = track.m_w < 4.f ? track.m_w : 4.f;
  auto x = track.m_x + (track.m_w - tick) * ratio;
  draw->draw_rectangle({x, center - track.m_h * 0.4f, tick, track.m_h * 0.8f},
    get_focused() ? style->m_text : style->m_accent);
  if (track.m_x > row.m_x)
    draw->draw_text(m_name, row.m_x, row.m_y, style->m_text, get_font(*style), row.m_h);
  if (m_show_value)
  {
    char label[32];
    format(label, current);
    draw->push_clip(row);
    draw->draw_text(label, track.m_x + track.m_w + style->m_padding, row.m_y,
      style->m_text, get_value_font(*style), row.m_h);
    draw->pop_clip();
  }
}
