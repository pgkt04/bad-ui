#include "ui_frame_stats.h"

#include <cmath>
#include <cstdio>
#include <limits>

ui_frame_stats::ui_frame_stats(std::size_t capacity, float budget_ms)
  : m_frames(capacity),
    m_budget_ms(std::isfinite(budget_ms) && budget_ms > 0.f ? budget_ms : 1000.f / 60.f)
{
}

void ui_frame_stats::add_frame(float milliseconds)
{
  if (m_frames.empty() || !std::isfinite(milliseconds) || milliseconds <= 0.f)
    return;

  auto expired = 0.f;
  if (m_count == m_frames.size())
  {
    expired = m_frames[m_next];
    m_total_ms -= expired;
    if (expired > m_budget_ms)
      --m_over_budget;
  }
  else
    ++m_count;

  m_frames[m_next] = milliseconds;
  if (++m_next == m_frames.size())
    m_next = 0;

  m_total_ms += milliseconds;
  if (milliseconds > m_budget_ms)
    ++m_over_budget;

  if (milliseconds >= m_worst_ms)
    m_worst_ms = milliseconds;
  else if (expired == m_worst_ms)
  {
    // Rebuild the sum too: an extreme outlier can hide small frame times.
    m_worst_ms = 0.f;
    m_total_ms = 0.;
    for (auto frame : m_frames)
    {
      if (frame > m_worst_ms)
        m_worst_ms = frame;
      m_total_ms += frame;
    }
  }
}

void ui_frame_stats::clear()
{
  m_next = 0;
  m_count = 0;
  m_over_budget = 0;
  m_total_ms = 0.;
  m_worst_ms = 0.f;
}

float ui_frame_stats::fps() const
{
  if (!m_count)
    return 0.f;

  auto rate = 1000. * m_count / m_total_ms;
  auto limit = (std::numeric_limits<float>::max)();
  return rate > limit ? limit : static_cast<float>(rate);
}

float ui_frame_stats::mean_ms() const
{
  return m_count ? static_cast<float>(m_total_ms / m_count) : 0.f;
}

bool ui_frame_stats::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);
  return true;
}

float ui_frame_stats::get_row_height(const ui_style& style) const
{
  auto value_font = style.m_value_font.resolve(get_font(style));
  return ui_object::get_row_height(style) + style.line_height(value_font) + 2.f * style.m_padding + 2.f;
}

float ui_frame_stats::get_min_width(std::shared_ptr<ui_style> style)
{
  auto font = get_font(*style);
  auto label = style->measure_text("Over budget", font);
  auto value = style->measure_text("8888/8888", style->m_value_font.resolve(font));
  auto width = 4.f * ((label > value ? label : value) + 5.f * style->m_padding);
  return width > 440.f ? width : 440.f;
}

void ui_frame_stats::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto style = get_style();
  if (!style)
    return;

  auto dim = get_dimensions();
  auto step = dim.m_w * 0.25f;
  auto pad = style->m_padding;
  if (step <= pad || dim.m_h <= 0.f)
    return;

  static const char* const labels[] = { "Avg FPS", "Mean (ms)", "Worst (ms)", "Over budget" };
  char values[4][48];
  if (m_count)
  {
    auto rate = fps();
    auto mean = mean_ms();
    std::snprintf(values[0], sizeof(values[0]), rate >= 100000.f ? "%.2g" : "%.1f", rate);
    std::snprintf(values[1], sizeof(values[1]), mean >= 10000.f ? "%.2g" : "%.2f", mean);
    std::snprintf(values[2], sizeof(values[2]), m_worst_ms >= 10000.f ? "%.2g" : "%.2f", m_worst_ms);
    std::snprintf(values[3], sizeof(values[3]), "%zu/%zu", m_over_budget, m_count);
  }

  auto font = get_font(*style);
  auto value_font = style->m_value_font.resolve(font);
  auto label_height = ui_object::get_row_height(*style);
  auto value_y = dim.m_y + pad + label_height + 2.f;
  auto label_color = style->text_tint(0.8f);
  for (int i = 0; i < 4; ++i)
  {
    ui_dimension cell(dim.m_x + i * step, dim.m_y, step - pad, dim.m_h);
    draw_ptr->draw_rectangle(cell, style->m_foreground);
    if (i == 3 && m_over_budget)
      draw_ptr->draw_rectangle(ui_dimension(cell.m_x, cell.m_y, 2.f, cell.m_h), style->m_accent);

    auto x = cell.m_x + 2.f * pad;
    draw_ptr->push_clip(cell);
    draw_ptr->draw_text(labels[i], x, dim.m_y + pad, label_color, font, label_height);
    draw_ptr->draw_text(m_count ? values[i] : "--", x, value_y, style->m_text, value_font);
    draw_ptr->pop_clip();
  }
}
