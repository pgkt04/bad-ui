#include "ui_tree.h"

#include <cmath>
#include <utility>

static ui_dimension tree_icon(ui_dimension area, int depth)
{
  float indent = std::fmin(depth * area.m_h * .75f, std::fmax(0.f, area.m_w - area.m_h * 3.f));
  return {area.m_x + indent, area.m_y, area.m_h, area.m_h};
}

ui_tree::node::node(std::string text, int parent, int depth, bool expanded)
  : label(std::move(text)), parent(parent), depth(depth), expanded(expanded)
{
}

ui_tree::ui_tree(float height) : ui_row_view(height, false)
{
}

int ui_tree::add_node(std::string label, int parent, bool expanded)
{
  int id = static_cast<int>(m_nodes.size());
  if (parent < -1 || parent >= id)
    return -1;

  int depth = parent < 0 ? 0 : m_nodes[parent].depth + 1;
  m_nodes.emplace_back(std::move(label), parent, depth, expanded);
  int& last = parent < 0 ? m_last_root : m_nodes[parent].last;
  if (last >= 0)
    m_nodes[last].next = id;
  else if (parent >= 0)
    m_nodes[parent].first = id;
  last = id;
  m_dirty = true;
  return id;
}

void ui_tree::clear()
{
  m_nodes.clear();
  m_visible.clear();
  m_dirty = false;
  m_last_root = -1;
  reset_scroll();
  select_node(-1);
}

void ui_tree::flatten() const
{
  if (!m_dirty)
    return;
  m_visible.clear();
  int id = 0;
  while (id >= 0)
  {
    const auto& item = m_nodes[id];
    item.row = static_cast<int>(m_visible.size());
    m_visible.push_back(id);
    if (item.expanded && item.first >= 0)
    {
      id = item.first;
      continue;
    }
    while (id >= 0 && m_nodes[id].next < 0)
      id = m_nodes[id].parent;
    if (id >= 0)
      id = m_nodes[id].next;
  }
  m_dirty = false;
}

int ui_tree::visible_count() const
{
  flatten();
  return static_cast<int>(m_visible.size());
}

int ui_tree::visible_node(int index) const
{
  return index >= 0 && index < visible_count() ? m_visible[index] : -1;
}

int ui_tree::current_index() const
{
  flatten();
  return m_selected < 0 ? -1 : m_nodes[m_selected].row;
}

bool ui_tree::expanded(int id) const
{
  return id >= 0 && id < static_cast<int>(m_nodes.size()) && m_nodes[id].expanded;
}

void ui_tree::set_expanded(int id, bool expand)
{
  if (id < 0 || id >= static_cast<int>(m_nodes.size()) || m_nodes[id].expanded == expand)
    return;
  m_nodes[id].expanded = expand;
  m_dirty = true;
  if (!expand && m_selected >= 0)
  {
    int ancestor = m_selected;
    while (m_nodes[ancestor].depth > m_nodes[id].depth)
      ancestor = m_nodes[ancestor].parent;
    if (ancestor == id)
      select_node(id);
  }
}

void ui_tree::select_node(int id)
{
  if (id < -1 || id >= static_cast<int>(m_nodes.size()))
    return;
  if (id >= 0)
  {
    int row = m_nodes[id].row;
    if (m_dirty || row < 0 || row >= static_cast<int>(m_visible.size()) || m_visible[row] != id)
    {
      for (int parent = m_nodes[id].parent; parent >= 0; parent = m_nodes[parent].parent)
      {
        if (!m_nodes[parent].expanded)
        {
          m_nodes[parent].expanded = true;
          m_dirty = true;
        }
      }
    }
    reveal_selection();
  }
  if (m_selected != id)
  {
    m_selected = id;
    notify_change();
  }
}

void ui_tree::select_index(int index)
{
  select_node(visible_node(index));
}

void ui_tree::input(ui_input& input)
{
  if (!input.focus_lost && !input.handled && m_selected >= 0 &&
      (input.key == ui_key_left || input.key == ui_key_right || input.key == ui_key_space))
  {
    input.handled = true;
    const auto& item = m_nodes[m_selected];
    if (input.key == ui_key_left)
    {
      if (item.first >= 0 && item.expanded)
        set_expanded(m_selected, false);
      else if (item.parent >= 0)
        select_node(item.parent);
    }
    else if (item.first >= 0)
    {
      if (input.key == ui_key_space || !item.expanded)
        set_expanded(m_selected, !item.expanded);
      else
        select_node(item.first);
    }
    reveal_selection();
    return;
  }
  ui_row_view::input(input);
}

void ui_tree::press(int index, ui_dimension area, const ui_mouse& mouse)
{
  int id = m_visible[index];
  const auto& item = m_nodes[id];
  auto icon = tree_icon(area, item.depth);
  if (item.first >= 0 && ((mouse.pos_x >= icon.m_x && mouse.pos_x < icon.m_x + icon.m_w) || mouse.buttons[ui_button_double]))
    set_expanded(id, !item.expanded);
  else
    select_node(id);
}

void ui_tree::draw_row(ui_draw& draw, const ui_style& style, ui_dimension area, int index) const
{
  const auto& item = m_nodes[m_visible[index]];
  auto icon = tree_icon(area, item.depth);
  float cx = icon.m_x + icon.m_w * .5f;
  float cy = icon.m_y + icon.m_h * .5f;
  auto color = style.text_tint(.75f);
  if (item.first < 0)
    draw.draw_circle(cx, cy, 1.5f, style.text_tint(.45f));
  else if (item.expanded)
    draw.draw_chevron(icon, false, color);
  else
  {
    float dx = icon.m_w * .14f, dy = icon.m_h * .25f;
    draw.draw_line(cx - dx, cy - dy, cx + dx, cy, color);
    draw.draw_line(cx + dx, cy, cx - dx, cy + dy, color);
  }
  draw.draw_text(item.label.c_str(), icon.m_x + icon.m_w + style.m_padding, area.m_y, style.m_text, get_font(style), area.m_h);
}
