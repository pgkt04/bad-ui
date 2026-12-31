#include "ui_inspector.h"

#include <cmath>
#include <cstdio>

ui_watch::ui_watch(float height) : ui_row_view(height, true)
{
}

std::size_t ui_watch::find(const std::string& name) const
{
  std::size_t i = 0;
  while (i < m_items.size() && m_items[i].name != name)
    ++i;
  return i;
}

bool ui_watch::bind(const std::string& name, kind type, std::function<double()> read)
{
  if (name.empty())
    return false;
  auto index = find(name);
  if (index == m_items.size())
  {
    m_items.emplace_back();
    m_items.back().name = name;
  }
  auto& entry = m_items[index];
  entry.type = type;
  entry.read = std::move(read);
  entry.count = entry.next = 0;
  entry.pinned = true;
  refresh();
  return true;
}

bool ui_watch::pin(const std::string& name, const bool* value)
{
  return value && bind(name, kind::boolean, [value] { return *value; });
}

bool ui_watch::pin(const std::string& name, const int* value)
{
  return value && bind(name, kind::integer, [value] { return *value; });
}

bool ui_watch::pin(const std::string& name, const float* value)
{
  return value && bind(name, kind::single, [value] { return *value; });
}

bool ui_watch::pin(const std::string& name, const double* value)
{
  return value && bind(name, kind::real, [value] { return *value; });
}

bool ui_watch::set_pinned(const std::string& name, bool pinned)
{
  auto index = find(name);
  if (index == m_items.size() || m_items[index].pinned == pinned)
    return false;
  auto& entry = m_items[index];
  entry.pinned = pinned;
  entry.count = entry.next = 0;
  refresh();
  return true;
}

bool ui_watch::pin(const std::string& name)
{
  return set_pinned(name, true);
}

bool ui_watch::unpin(const std::string& name)
{
  return set_pinned(name, false);
}

bool ui_watch::remove(const std::string& name)
{
  auto index = find(name);
  if (index == m_items.size())
    return false;
  m_items.erase(m_items.begin() + index);
  refresh();
  return true;
}

bool ui_watch::pinned(const std::string& name) const
{
  auto index = find(name);
  return index != m_items.size() && m_items[index].pinned;
}

void ui_watch::item::format(double number, char* text, std::size_t size) const
{
  switch (type)
  {
  case kind::boolean: std::snprintf(text, size, "%s", number ? "true" : "false"); break;
  case kind::integer: std::snprintf(text, size, "%d", static_cast<int>(number)); break;
  case kind::single: std::snprintf(text, size, "%.6g", number); break;
  case kind::real: std::snprintf(text, size, "%.12g", number); break;
  }
}

std::string ui_watch::value(const std::string& name) const
{
  auto i = find(name);
  if (i == m_items.size())
    return {};
  const auto& entry = m_items[i];
  char text[48];
  entry.format(entry.read(), text, sizeof(text));
  return text;
}

void ui_watch::refresh()
{
  m_visible.clear();
  m_pinned = 0;
  for (std::size_t i = 0; i < m_items.size(); ++i)
  {
    if (m_items[i].pinned)
      ++m_pinned;
    if (m_all || m_items[i].pinned)
      m_visible.push_back(i);
  }
  if (m_cursor >= visible_count())
    m_cursor = visible_count() - 1;
}

void ui_watch::select_index(int index)
{
  m_cursor = index;
  reveal_selection();
}

void ui_watch::show_all(bool all)
{
  if (m_all != all)
  {
    m_all = all;
    m_cursor = -1;
    reset_scroll();
    refresh();
  }
}

void ui_watch::toggle(int index)
{
  m_cursor = index;
  const auto& entry = m_items[m_visible[index]];
  set_pinned(entry.name, !entry.pinned);
  notify_change();
}

void ui_watch::press(int index, ui_dimension area, const ui_mouse& mouse)
{
  if (index < 0)
    show_all(mouse.pos_x >= area.m_x + area.m_w * 0.5f);
  else
    toggle(index);
}

void ui_watch::input(ui_input& event)
{
  if (!event.handled && event.keyboard())
  {
    if (event.key == ui_key_left || event.key == ui_key_right)
    {
      show_all(event.key == ui_key_right);
      event.handled = true;
      return;
    }
    if (m_cursor >= 0 && (event.key == ui_key_enter || event.key == ui_key_space))
    {
      event.handled = true;
      toggle(m_cursor);
      return;
    }
  }
  ui_row_view::input(event);
}

float ui_watch::get_min_width(std::shared_ptr<ui_style> style)
{
  auto font = get_font(*style);
  return 2.f * style->measure_text("Pinned (100)", font) + 5.f * style->m_padding + 10.f;
}

void ui_watch::item::plot(double number, ui_draw& draw, ui_dimension area, ui_color color) const
{
  if (!std::isfinite(number))
  {
    count = next = 0;
    return;
  }
  samples[next] = number;
  next = (next + 1) % samples.size();
  if (count < samples.size())
    ++count;
  if (count < 2)
    return;
  auto low = number, high = number;
  for (std::size_t i = 0; i < count; ++i)
  {
    if (samples[i] < low) low = samples[i];
    if (samples[i] > high) high = samples[i];
  }
  auto step = area.m_w / (samples.size() - 1);
  auto x = area.m_x + area.m_w - (count - 1) * step;
  if (low == high)
  {
    auto mid = area.m_y + area.m_h * 0.5f;
    draw.draw_line(x, mid, area.m_x + area.m_w, mid, color);
    return;
  }
  auto scale = std::isfinite(high - low) ? 1. : 0.5;
  auto span = high * scale - low * scale;
  float y = 0.f;
  for (std::size_t i = 0; i < count; ++i)
  {
    auto value = samples[(next + samples.size() - count + i) % samples.size()];
    auto fraction = (high * scale - value * scale) / span;
    auto top = area.m_y + static_cast<float>(fraction) * area.m_h;
    if (i)
      draw.draw_line(x - step, y, x, top, color);
    y = top;
    x += step;
  }
}

void ui_watch::draw_row(ui_draw& draw, const ui_style& style, ui_dimension area, int index) const
{
  auto font = get_font(style);
  auto pad = style.m_padding;
  char text[48];
  if (index < 0)
  {
    area.m_w *= 0.5f;
    for (int i = 0; i < 2; ++i)
    {
      auto active = m_all == (i != 0);
      std::snprintf(text, sizeof(text), i ? "All (%d)" : "Pinned (%d)", i ? static_cast<int>(m_items.size()) : m_pinned);
      draw.push_clip(area);
      draw.draw_text(text, area.m_x + pad, area.m_y, active ? style.m_text : style.text_tint(0.65f), font, area.m_h);
      if (active)
        draw.draw_rectangle({ area.m_x, area.m_y + area.m_h - 2.f, area.m_w, 2.f }, style.m_accent);
      draw.pop_clip();
      area.m_x += area.m_w;
    }
    return;
  }
  const auto& entry = m_items[m_visible[index]];
  auto left = area.m_x + pad;
  auto right = area.m_x + area.m_w - pad;
  auto mid = area.m_y + area.m_h * 0.5f;
  auto marker = entry.pinned ? style.text_tint(0.74f) : style.m_accent;
  draw.draw_line(left, mid, left + 8.f, mid, marker);
  if (!entry.pinned)
    draw.draw_line(left + 4.f, mid - 4.f, left + 4.f, mid + 4.f, marker);
  left += 8.f + pad;
  if (entry.pinned)
  {
    auto number = entry.read();
    entry.format(number, text, sizeof(text));
    auto width = draw.measure_text(text, font);
    auto plot_width = std::fmin(72.f, area.m_w * 0.23f);
    if (entry.type != kind::boolean && right - left > width + plot_width + 96.f)
    {
      right -= plot_width;
      entry.plot(number, draw, { right, area.m_y + 4.f, plot_width, area.m_h - 8.f }, style.m_accent);
      right -= pad;
    }
    right = std::fmax(left, right - width);
    draw.draw_text(text, right, area.m_y, style.m_text, font, area.m_h);
    right -= pad;
  }
  draw.push_clip({ left, area.m_y, right - left, area.m_h });
  draw.draw_text(entry.name.c_str(), left, area.m_y, entry.pinned ? style.m_text : style.text_tint(0.65f), font, area.m_h);
  draw.pop_clip();
}
