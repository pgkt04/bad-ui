#include "ui_plot.h"

#include <cmath>
#include <cstdio>
#include <limits>

ui_plot::ui_plot(const char* name, std::size_t capacity, float height, const char* unit)
  : m_name(name), m_unit(unit ? unit : ""), m_height(height),
    m_reference(std::numeric_limits<float>::quiet_NaN()), m_samples(capacity)
{
}

void ui_plot::add_sample(float value)
{
  if (m_samples.empty() || !std::isfinite(value))
    return;

  if (m_count < m_samples.size())
    m_samples[m_count++] = value;
  else
  {
    m_samples[m_first++] = value;
    if (m_first == m_count)
      m_first = 0;
  }
}

void ui_plot::clear()
{
  m_count = m_first = 0;
}

float ui_plot::sample(std::size_t index) const
{
  auto slot = m_first + index;
  return m_samples[slot < m_samples.size() ? slot : slot - m_samples.size()];
}

float ui_plot::get_row_height(const ui_style& style) const
{
  auto value_height = style.line_height(style.m_value_font.resolve(get_font(style)));
  auto minimum = std::fmax(ui_object::get_row_height(style), value_height) + style.m_padding + 8.f;
  return m_height > minimum ? m_height : minimum;
}

bool ui_plot::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);
  return true;
}

void ui_plot::input(ui_input& input)
{
  m_mouse = input.mouse;
}

std::size_t ui_plot::draw_graph(ui_draw& draw, const ui_style& style, ui_dimension area, ui_font font, float row) const
{
  if (area.m_w < 8.f || area.m_h < 8.f)
    return m_count;

  draw.draw_rectangle(area, style.m_foreground);
  if (!m_count)
    return m_count;

  // Round out the range and keep small fluctuations from filling the graph.
  // Use doubles so a span between opposite finite floats cannot overflow.
  double low = std::isfinite(m_reference) ? m_reference : sample(0);
  double high = low;
  for (std::size_t i = 0; i < m_count; ++i)
  {
    auto value = sample(i);
    if (value < low) low = value;
    if (value > high) high = value;
  }
  auto magnitude = std::fmax(std::fabs(low), std::fabs(high));
  auto margin = magnitude ? std::fmax((high - low) * 0.08, magnitude * 0.05) : 1.0;
  auto step = std::pow(10.0, std::floor(std::log10(margin)));
  low = std::floor((low - margin) / step) * step;
  high = std::ceil((high + margin) / step) * step;

  auto left = area.m_x + 3.f;
  auto right = area.m_x + area.m_w - 3.f;
  auto top = area.m_y + 3.f;
  auto bottom = area.m_y + area.m_h - 3.f;
  if (area.m_h >= 2.f * row)
  {
    char upper[24], lower[24];
    std::snprintf(upper, sizeof(upper), "%.4g", high);
    std::snprintf(lower, sizeof(lower), "%.4g", low);
    auto upper_w = draw.measure_text(upper, font);
    auto lower_w = draw.measure_text(lower, font);
    auto gutter = std::fmax(draw.measure_text("000.0", font), std::fmax(upper_w, lower_w));
    if (gutter + style.m_padding < area.m_w * 0.4f)
    {
      auto color = style.text_tint(0.78f);
      auto axis = left + gutter;
      draw.draw_text(upper, axis - upper_w, area.m_y, color, font, row);
      draw.draw_text(lower, axis - lower_w, area.m_y + area.m_h - row, color, font, row);
      left = axis + style.m_padding;
      top = area.m_y + row * 0.5f;
      bottom = area.m_y + area.m_h - row * 0.5f;
    }
  }

  auto grid = style.text_tint(0.12f);
  auto columns = right - left > 480.f ? 8 : 4;
  for (int i = 0; i <= columns; ++i)
  {
    auto x = left + (right - left) * i / columns;
    draw.draw_line(x, top, x, bottom, grid);
  }
  for (int i = 0; i <= 4; ++i)
  {
    auto y = top + (bottom - top) * i * 0.25f;
    draw.draw_line(left, y, right, y, grid);
  }

  auto scale = (bottom - top) / (high - low);
  auto y_at = [=](float value) { return top + static_cast<float>((high - value) * scale); };
  if (std::isfinite(m_reference))
  {
    auto y = y_at(m_reference);
    draw.draw_line(left, y, right, y, style.text_tint(0.45f));
  }

  // Reserve the unfilled part of the history on the left, even after a clear.
  auto dx = (right - left) / (m_samples.size() > 1 ? m_samples.size() - 1 : 1);
  auto x_at = [=](std::size_t index) { return right - (m_count - 1 - index) * dx; };
  auto hovered = m_count;
  if (UI_IN_AREA(m_mouse, area) && m_mouse.pos_x >= x_at(0) - 3.f)
  {
    auto age = std::round((right - m_mouse.pos_x) / dx);
    hovered = age >= m_count ? 0 : m_count - 1 - static_cast<std::size_t>(age > 0.f ? age : 0.f);
    auto x = x_at(hovered);
    draw.draw_line(x, top, x, bottom, style.m_text);
  }

  auto x = x_at(0);
  auto y = y_at(sample(0));
  for (std::size_t i = 1; i < m_count; ++i)
  {
    auto next_x = x_at(i);
    auto next_y = y_at(sample(i));
    draw.draw_line(x, y, next_x, next_y, style.m_accent);
    x = next_x;
    y = next_y;
  }
  draw.draw_circle(x, y, 2.5f, style.m_accent);
  if (hovered < m_count)
    draw.draw_circle(x_at(hovered), y_at(sample(hovered)), 3.f, style.m_text);
  return hovered;
}

void ui_plot::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto style = get_style();
  if (!style)
    return;

  auto dim = get_dimensions();
  dim.m_w -= style->m_padding;
  if (dim.m_w <= 0.f || dim.m_h <= 0.f)
    return;

  auto name_font = get_font(*style);
  auto font = style->m_value_font.resolve(name_font);
  auto row = std::fmax(ui_object::get_row_height(*style), draw_ptr->line_height(font));
  auto gap = style->m_padding * 2.f;
  auto header = row + style->m_padding;
  draw_ptr->push_clip(dim);
  auto hovered = draw_graph(*draw_ptr, *style,
    ui_dimension(dim.m_x, dim.m_y + header, dim.m_w, dim.m_h - header), font, row);

  char reading[64] = "No samples";
  char detail[96] = {};
  auto space = *m_unit ? " " : "";
  if (m_count)
    std::snprintf(reading, sizeof(reading), "Latest %.4g%s%s", sample(m_count - 1), space, m_unit);
  if (hovered < m_count)
  {
    auto age = m_count - 1 - hovered;
    std::snprintf(detail, sizeof(detail), "%zu frame%s ago: %.4g%s%s",
      age, age == 1 ? "" : "s", sample(hovered), space, m_unit);
  }
  else if (std::isfinite(m_reference))
    std::snprintf(detail, sizeof(detail), "Target %.4g%s%s", m_reference, space, m_unit);

  auto name_w = draw_ptr->measure_text(m_name, name_font);
  auto reading_w = draw_ptr->measure_text(reading, font);
  auto detail_w = draw_ptr->measure_text(detail, font);
  auto available = dim.m_w;
  if (reading_w <= available && (hovered == m_count || reading_w + gap * 2.f + detail_w <= available))
  {
    available -= reading_w;
    draw_ptr->draw_text(reading, dim.m_x + available, dim.m_y, style->m_text, font, row);
    available -= gap * 2.f;
  }
  if (*detail && detail_w <= available && (hovered < m_count || name_w + gap + detail_w <= available))
  {
    available -= detail_w;
    draw_ptr->draw_text(detail, dim.m_x + available, dim.m_y, style->text_tint(0.8f), font, row);
    available -= gap;
  }
  if (name_w <= available)
    draw_ptr->draw_text(m_name, dim.m_x, dim.m_y, style->m_text, name_font, row);
  draw_ptr->pop_clip();
}
