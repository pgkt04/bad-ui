#include "ui_node.h"

ui_node::ui_node(const char* title, float local_x, float local_y, float width)
{
  m_title = title;
  m_font_role = &ui_style::m_title_font;
  m_local_x = local_x;
  m_local_y = local_y;
  m_width = width;
  m_dragging = false;
  m_drag_dx = 0.f;
  m_drag_dy = 0.f;
}

void ui_node::push(std::shared_ptr<ui_object> object)
{
  add_child(object);
}

int ui_node::add_input(int row)
{
  m_ports.push_back(ui_node_port{ true, row });
  return static_cast<int>(m_ports.size()) - 1;
}

int ui_node::add_output(int row)
{
  m_ports.push_back(ui_node_port{ false, row });
  return static_cast<int>(m_ports.size()) - 1;
}

int ui_node::get_port_count() const
{
  return static_cast<int>(m_ports.size());
}

ui_node_port ui_node::get_port(int index) const
{
  if (index < 0 || index >= static_cast<int>(m_ports.size()))
    return ui_node_port{ true, 0 };

  return m_ports[static_cast<size_t>(index)];
}

void ui_node::cancel_input()
{
  m_dragging = false;
  ui_parent::cancel_input();
}

bool ui_node::port_visible(int index) const
{
  if (!get_visible() || index < 0 || index >= get_port_count())
    return false;
  auto row = m_ports[index].m_row;
  return row >= 0 && static_cast<size_t>(row) < get_children().size() && get_children()[row]->get_visible();
}

void ui_node::get_port_pos(int index, float& out_x, float& out_y)
{
  auto style = get_style();

  out_x = 0.f;
  out_y = 0.f;

  // Style is unset until the first think has run; canvas queries may race
  // that on freshly pushed nodes.
  //
  if (!style || index < 0 || index >= static_cast<int>(m_ports.size()))
    return;

  auto dim = get_dimensions();
  auto port = m_ports[static_cast<size_t>(index)];

  const auto& children = get_children();
  if (port.m_row < 0 || static_cast<size_t>(port.m_row) >= children.size())
    return;

  auto row = children[static_cast<size_t>(port.m_row)]->get_dimensions();
  out_x = port.m_is_input ? dim.m_x : dim.m_x + dim.m_w;
  out_y = row.m_y + row.m_h * 0.5f;
}

void ui_node::input(ui_input& input)
{
  auto style = get_style();

  if (!style)
    return;

  set_input(input);

  auto fresh_press = take_fresh_press(input);
  auto dim = get_dimensions();

  if (!input.mouse.buttons[ui_button_left])
    m_dragging = false;

  if (m_dragging)
  {
    // Keep the title drag captured until release; local position follows the
    // mouse relative to the canvas origin stored in parent dimensions.
    //
    auto origin = get_parent_dimensions();
    m_local_x = input.mouse.pos_x - origin.m_x - m_drag_dx;
    m_local_y = input.mouse.pos_y - origin.m_y - m_drag_dy;
    input.handled = true;
    return;
  }

  input_children(input, false);

  if (input.handled)
    return;

  auto title = dim;
  title.m_h = get_row_height(*style);
  if (fresh_press && UI_IN_AREA(input.mouse, title))
  {
    m_dragging = true;
    m_drag_dx = input.mouse.pos_x - dim.m_x;
    m_drag_dy = input.mouse.pos_y - dim.m_y;
    input.handled = true;
    return;
  }

  // Swallow presses anywhere on the node body so they cannot fall through to
  // the canvas below (pan or nodes underneath).
  //
  if (input.mouse.buttons[ui_button_left] && UI_IN_AREA(input.mouse, dim))
    input.handled = true;
}

bool ui_node::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);

  auto origin = get_parent_dimensions();
  auto offset = get_row_height(*style_ptr) + style_ptr->m_padding;
  auto height = offset;
  auto width = m_width;
  for (const auto& child : get_children())
  {
    if (!child->get_visible())
      continue;
    auto row = child->get_dimensions();
    row.m_h = child->get_row_height(*style_ptr);
    child->set_dimensions(row);
    height += row.m_h + style_ptr->m_padding;
    auto required = child->get_min_width(style_ptr) + style_ptr->m_padding;
    if (required > width)
      width = required;
  }
  auto title_width = style_ptr->measure_text(m_title, get_font(*style_ptr)) + style_ptr->m_padding * 2.f;
  if (title_width > width)
    width = title_width;

  auto dim = ui_dimension(origin.m_x + m_local_x, origin.m_y + m_local_y, width, height);
  set_dimensions(dim);
  for (const auto& child : get_children())
  {
    if (!child->get_visible())
      continue;
    auto row_height = child->get_dimensions().m_h;
    child->set_parent_dimensions(dim);
    child->set_dimensions(ui_dimension(dim.m_x + style_ptr->m_padding, dim.m_y + offset,
      dim.m_w - style_ptr->m_padding, row_height));
    child->think(style_ptr);
    offset += row_height + style_ptr->m_padding;
  }

  return true;
}

void ui_node::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto style = get_style();

  if (!style)
    return;

  auto dim = get_dimensions();
  auto title = dim;
  title.m_h = get_row_height(*style);

  // Opaque background first (hides grid/wires), then a translucent foreground
  // wash so the body reads slightly lighter than the canvas behind it.
  //
  draw_ptr->draw_rectangle(dim, style->m_background);
  draw_ptr->draw_rectangle(dim, ui_color(style->m_foreground.m_r,
    style->m_foreground.m_g, style->m_foreground.m_b, 40.f));
  draw_ptr->draw_rectangle(title, style->m_foreground);
  draw_ptr->draw_text(m_title, title.m_x + style->m_padding, title.m_y, style->m_text, get_font(*style), title.m_h);

  render_children(draw_ptr, false);

  // Ports last so they sit on top of the node edges.
  //
  for (auto i = 0; i < get_port_count(); i++)
  {
    float px = 0.f;
    float py = 0.f;
    if (!port_visible(i))
      continue;
    get_port_pos(i, px, py);
    draw_ptr->draw_circle(px, py, 4.f, style->m_foreground);
    draw_ptr->draw_circle(px, py, 2.5f, style->m_text);
  }
}
