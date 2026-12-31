#include "ui_group.h"

ui_group::ui_group(bool visible) : m_framed(visible)
{
  set_dynamic(true);
  set_is_group(true);
  set_scroll_enabled(true);
  split();
}

void ui_group::split()
{
  auto column = std::make_shared<ui_column>(m_framed);
  column->set_scroll_enabled(m_framed && get_scroll_enabled());
  ui_parent::add_child(std::move(column));
}

void ui_group::push(std::shared_ptr<ui_object> object)
{
  add_child(std::move(object));
}

void ui_group::add_child(std::shared_ptr<ui_object> object)
{
  if (get_children().empty())
    split();
  auto& column = static_cast<ui_column&>(*get_children().back());
  column.push(std::move(object));
}

bool ui_group::remove(ui_object& child)
{
  if (child.get_parent() == this)
    return ui_parent::remove(child);
  for (const auto& column : get_children())
    if (column.get() == child.get_parent())
      return std::static_pointer_cast<ui_column>(column)->remove(child);
  return false;
}

void ui_group::input(ui_input& input)
{
  input_children(input, false);
}

bool ui_group::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);
  if (begin_layout(*style_ptr))
  {
    int count = 0;
    for (const auto& child : get_children())
      if (child->get_visible())
        ++count;
    if (!count)
      return true;

    // Frameless rails compensate for the padding of their nested frames,
    // so a single padding separates columns at either level.
    auto area = get_dimensions();
    auto padding = style_ptr->m_padding;
    auto frame_width = (area.m_w - padding * (count + 1)) / count;
    auto inset = m_framed ? 0.f : padding;
    auto width = frame_width + inset * 2.f;
    auto x = area.m_x + padding - inset;
    for (const auto& child : get_children())
    {
      if (!child->get_visible())
        continue;
      auto& column = static_cast<ui_column&>(*child);
      column.set_scroll_enabled(m_framed && get_scroll_enabled());
      column.set_parent_dimensions(area);
      column.set_dimensions(ui_dimension(x, area.m_y, width > 0.f ? width : 0.f, area.m_h));
      x += frame_width + padding;
    }
  }

  think_children(style_ptr);
  return true;
}

void ui_group::render(std::shared_ptr<ui_draw> draw_ptr)
{
  render_children(draw_ptr, false);
}

float ui_group::get_min_width(std::shared_ptr<ui_style> style)
{
  int columns = 0;
  float widest = 0.f;
  for (const auto& child : get_children())
  {
    if (!child->get_visible())
      continue;
    ++columns;
    auto width = child->get_min_width(style);
    if (width > widest)
      widest = width;
  }
  auto frame = m_framed ? widest + 2.f : widest - style->m_padding * 2.f;
  return columns * (frame > 0.f ? frame : 0.f) + (columns + 1) * style->m_padding;
}

float ui_group::get_row_height(const ui_style& style) const
{
  float tallest = 0.f;
  for (const auto& child : get_children())
  {
    if (!child->get_visible())
      continue;
    auto height = child->get_row_height(style);
    if (height > tallest)
      tallest = height;
  }
  return tallest;
}
