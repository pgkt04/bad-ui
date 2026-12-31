#include "ui_form.h"
#include "ui_canvas.h"
#include <algorithm>
#include <cmath>

static float clamp_rounding(float value)
{
  if (value < 0.f)
    return 0.f;

  if (value > 1.f)
    return 1.f;

  return value;
}

static float rounded_rect_radius(ui_dimension dimension, float rounding)
{
  auto max_radius = dimension.m_w < dimension.m_h ? dimension.m_w * 0.5f : dimension.m_h * 0.5f;

  return max_radius * clamp_rounding(rounding);
}

static float max_float(float a, float b)
{
  return a > b ? a : b;
}

static ui_dimension get_resize_grip_area(ui_dimension dimension, std::shared_ptr<ui_style> style)
{
  auto size = style->m_control_height;
  auto inset = 0.f;

  if (size < 12.f)
    size = 12.f;

  if (style->m_window_rounding_enabled)
  {
    // The resize grip is an overlay, but rounded windows clip the visual corner
    // away. Move the grip inward so it stays inside the visible window shape.
    inset = rounded_rect_radius(dimension, style->m_window_rounding) * 0.3f;
  }

  return ui_dimension(
    dimension.m_x + dimension.m_w - size - inset,
    dimension.m_y + dimension.m_h - size - inset,
    size,
    size
  );
}

static void draw_rounded_rect_with_radius(std::shared_ptr<ui_draw> draw_ptr, ui_dimension dimension, ui_color color, float radius, bool top_only)
{
  if (radius <= 0.f)
  {
    draw_ptr->draw_rectangle(dimension, color);
    return;
  }

  auto y0 = static_cast<int>(std::floor(dimension.m_y));
  auto y1 = static_cast<int>(std::ceil(dimension.m_y + dimension.m_h));

  for (auto y = y0; y < y1; y++)
  {
    auto fy = static_cast<float>(y) + 0.5f;
    auto inset = 0.f;
    auto top_distance = fy - dimension.m_y;
    auto bottom_distance = dimension.m_y + dimension.m_h - fy;

    if (top_distance < radius)
    {
      auto dy = radius - top_distance;
      inset = radius - std::sqrt(radius * radius - dy * dy);
    }
    else if (!top_only && bottom_distance < radius)
    {
      auto dy = radius - bottom_distance;
      inset = radius - std::sqrt(radius * radius - dy * dy);
    }

    auto x = dimension.m_x + inset;
    auto w = dimension.m_w - inset * 2.f;

    if (w > 0.f)
      draw_ptr->draw_rectangle(ui_dimension(x, static_cast<float>(y), w, 1.f), color);
  }
}

static void draw_cursor(std::shared_ptr<ui_draw> draw_ptr, float x, float y, ui_color color)
{
  auto shadow = ui_color(0, 0, 0, 180);

  draw_ptr->draw_line(x + 1.f, y + 1.f, x + 1.f, y + 17.f, shadow);
  draw_ptr->draw_line(x + 1.f, y + 1.f, x + 12.f, y + 12.f, shadow);
  draw_ptr->draw_line(x + 1.f, y + 17.f, x + 5.f, y + 13.f, shadow);
  draw_ptr->draw_line(x + 5.f, y + 13.f, x + 8.f, y + 20.f, shadow);
  draw_ptr->draw_line(x + 8.f, y + 20.f, x + 10.f, y + 19.f, shadow);
  draw_ptr->draw_line(x + 10.f, y + 19.f, x + 7.f, y + 12.f, shadow);
  draw_ptr->draw_line(x + 7.f, y + 12.f, x + 12.f, y + 12.f, shadow);

  draw_ptr->draw_line(x, y, x, y + 16.f, color);
  draw_ptr->draw_line(x, y, x + 11.f, y + 11.f, color);
  draw_ptr->draw_line(x, y + 16.f, x + 4.f, y + 12.f, color);
  draw_ptr->draw_line(x + 4.f, y + 12.f, x + 7.f, y + 19.f, color);
  draw_ptr->draw_line(x + 7.f, y + 19.f, x + 9.f, y + 18.f, color);
  draw_ptr->draw_line(x + 9.f, y + 18.f, x + 6.f, y + 11.f, color);
  draw_ptr->draw_line(x + 6.f, y + 11.f, x + 11.f, y + 11.f, color);
}

static void draw_resize_grip(std::shared_ptr<ui_draw> draw_ptr, ui_dimension grip, ui_color foreground)
{
  draw_ptr->draw_line(grip.m_x + grip.m_w - 3.f, grip.m_y + 3.f, grip.m_x + 3.f, grip.m_y + grip.m_h - 3.f, foreground);
  draw_ptr->draw_line(grip.m_x + grip.m_w - 3.f, grip.m_y + 7.f, grip.m_x + 7.f, grip.m_y + grip.m_h - 3.f, foreground);
  draw_ptr->draw_line(grip.m_x + grip.m_w - 3.f, grip.m_y + 11.f, grip.m_x + 11.f, grip.m_y + grip.m_h - 3.f, foreground);
}

// parent class for all controls
// tab_settings - 0 (none), 1 (top), 2 (bottom), 3 (left), 4 (right)
//
ui_form::ui_form(ui_dimension dimensions, const char* title, int tab_setting, bool depth_enable)
{
  set_dimensions(dimensions);
  m_font_role = &ui_style::m_title_font;
  m_title = title;
  m_mouse = {};
  m_last_mouse = {};
  m_resizing = false;
  m_resize_anchor_x = 0.f;
  m_resize_anchor_y = 0.f;
}

ui_form::~ui_form()
{
  if (m_focus_owner)
    m_focus_owner->m_focused = false;
  if (m_hover_owner)
    m_hover_owner->m_hovered = false;
}

void ui_form::set_closable(bool closable)
{
  if (m_closable == closable)
    return;
  m_closable = closable;
  invalidate_layout();
}

ui_dimension ui_form::close_area() const
{
  auto area = get_dimensions();
  auto size = std::fmin(m_title_height, std::fmin(area.m_w, area.m_h));
  return {area.m_x + area.m_w - size, area.m_y, size, size};
}

bool ui_form::close_hit(const ui_mouse& mouse) const
{
  if (!m_closable)
    return false;
  auto area = close_area();
  return UI_IN_AREA(mouse, area);
}

void ui_form::push(std::shared_ptr<ui_object> object)
{
  add_child(object);
}

bool ui_form::think(std::shared_ptr<ui_style> style_ptr)
{
  set_style(style_ptr);

  m_last_mouse.pos_x = m_mouse.pos_x;
  m_last_mouse.pos_y = m_mouse.pos_y;
  m_mouse.pos_x = get_input().mouse.pos_x;
  m_mouse.pos_y = get_input().mouse.pos_y;

  if (!get_visible())
    return false;

  auto key = style_ptr->layout_key();
  if (layout_dirty() || key != m_layout_key)
  {
    m_layout_key = key;
    m_min_width = style_ptr->m_window_min_width;
    m_min_height = style_ptr->m_window_min_height;
    auto font = get_font(*style_ptr);
    m_title_height = max_float(style_ptr->m_window_title_height, style_ptr->line_height(font));
    if (style_ptr->m_window_min_dynamic)
    {
      m_min_width = max_float(m_min_width, ui_parent::get_min_width(style_ptr));
      auto title_width = style_ptr->measure_text(m_title, font) + style_ptr->m_padding * 2.f;
      m_min_width = max_float(m_min_width, title_width + (m_closable ? m_title_height : 0.f));
    }
  }
  auto min_width = m_docked ? 0.f : m_min_width;
  auto min_height = m_docked ? 0.f : m_min_height;

  if (m_resizing)
  {
    // Track the cursor absolutely via the anchor grabbed on the press. Delta
    // accumulation would jitter once the size clamps at the minimum: leftward
    // movement gets swallowed by the clamp but any rightward wiggle would
    // still grow the window even with the cursor far past the corner.
    auto dimensions = get_dimensions();
    auto width = (m_mouse.pos_x + m_resize_anchor_x) - dimensions.m_x;
    auto height = (m_mouse.pos_y + m_resize_anchor_y) - dimensions.m_y;
    dimensions.m_w = max_float(width, min_width);
    dimensions.m_h = max_float(height, min_height);

    set_dimensions(dimensions);
  }
  // apply dragging
  else if (get_selected())
  {
    auto dimensions = get_dimensions();
    auto delta_x = (m_mouse.pos_x - m_last_mouse.pos_x);
    auto delta_y = (m_mouse.pos_y - m_last_mouse.pos_y);
    dimensions.m_x += delta_x;
    dimensions.m_y += delta_y;

    if (std::abs(delta_x) > 1.f || std::abs(delta_y) > 1.f)
      set_dimensions(dimensions);
  }

  // Enforce the minimum even outside of resizing, so e.g. switching to a tab
  // that needs more room grows the window.
  {
    auto dimensions = get_dimensions();

    if (dimensions.m_w < min_width || dimensions.m_h < min_height)
    {
      dimensions.m_w = max_float(dimensions.m_w, min_width);
      dimensions.m_h = max_float(dimensions.m_h, min_height);
      set_dimensions(dimensions);
    }
  }

  handle_relocations(style_ptr, m_title_height);

  think_children(style_ptr);

  return true;
}

static void gather_controls(const std::shared_ptr<ui_object>& node, std::vector<std::shared_ptr<ui_object>>& order)
{
  if (!node->get_enabled() || !node->get_visible())
    return;
  if (node->get_focusable())
    order.push_back(node);
  if (!node->children_active())
    return;
  if (auto parent = dynamic_cast<ui_parent*>(node.get()))
    for (const auto& child : parent->get_children())
      gather_controls(child, order);
  if (auto canvas = dynamic_cast<ui_canvas*>(node.get()))
    for (const auto& child : canvas->get_nodes())
      gather_controls(child, order);
}

std::vector<std::shared_ptr<ui_object>> ui_form::focus_order() const
{
  std::vector<std::shared_ptr<ui_object>> order;
  for (const auto& child : get_children())
    gather_controls(child, order);
  return order;
}

static std::shared_ptr<ui_object> pointer_target(const ui_parent& parent, const ui_mouse& mouse)
{
  const auto& children = parent.get_children();
  for (auto it = children.rbegin(); it != children.rend(); ++it)
  {
    const auto& child = *it;
    if (!child->get_visible() || !child->get_enabled())
      continue;
    auto area = child->get_dimensions();
    auto hit = child->hit_area();
    if (child->get_is_tab())
    {
      if (UI_IN_AREA(mouse, hit))
        return child;
      area.m_x = child->get_parent_dimensions().m_x;
      area.m_w = child->get_parent_dimensions().m_w;
      area.m_y += hit.m_h;
      area.m_h -= hit.m_h;
    }
    if (!(UI_IN_AREA(mouse, area)))
      continue;
    if (child->children_active())
    {
      if (auto nested = dynamic_cast<ui_parent*>(child.get()))
        if (auto target = pointer_target(*nested, mouse))
          return target;
      if (auto canvas = dynamic_cast<ui_canvas*>(child.get()))
      {
        const auto& nodes = canvas->get_nodes();
        for (auto n = nodes.rbegin(); n != nodes.rend(); ++n)
        {
          auto bounds = (*n)->get_dimensions();
          if ((*n)->get_visible() && (*n)->get_enabled() && UI_IN_AREA(mouse, bounds))
            return pointer_target(**n, mouse);
        }
      }
    }
    if (UI_IN_AREA(mouse, hit))
      return child;
  }
  return {};
}

void ui_form::update_focus(std::shared_ptr<ui_object> next)
{
  if (m_focus_owner == next)
    return;
  if (auto previous = std::move(m_focus_owner))
  {
    previous->m_focused = false;
    previous->focus_changed(false);
    if (previous->m_focus)
      previous->m_focus(false);
  }
  if (!next || next->form() != this || m_focus_owner)
    return;
  for (auto p = next.get(); p; p = p->get_parent())
    if (!p->get_enabled() || !p->get_visible() || (p != next.get() && !p->children_active()))
      return;
  m_focus_owner = next;
  next->m_focused = true;
  next->focus_changed(true);
  if (next->m_focus)
    next->m_focus(true);
}

void ui_form::focus_control(ui_object* object)
{
  if (!object)
    return update_focus(nullptr);
  for (const auto& child : focus_order())
    if (child.get() == object)
      return update_focus(child);
}

void ui_form::update_hover(std::shared_ptr<ui_object> next)
{
  if (m_hover_owner == next)
    return;
  if (auto previous = std::move(m_hover_owner))
  {
    previous->m_hovered = false;
    if (previous->m_hover)
      previous->m_hover(false);
  }
  if (next && next->form() == this)
  {
    m_hover_owner = next;
    m_hover_start = std::chrono::steady_clock::now();
    next->m_hovered = true;
    if (next->m_hover)
      next->m_hover(true);
  }
}

void ui_form::forget(ui_object& object)
{
  if (m_menu_owner.get() == &object)
    m_menu_owner.reset();
  if (m_hover_owner.get() == &object)
    update_hover(nullptr);
  if (m_focus_owner.get() == &object)
    update_focus(nullptr);
}

void ui_form::clear_focus()
{
  m_menu_owner.reset();
  update_focus(nullptr);
}

void ui_form::pointer_leave()
{
  m_inside = false;
  update_hover(nullptr);
}

void ui_form::cancel_input()
{
  clear_focus();
  pointer_leave();
  set_selected(false);
  m_resizing = m_right_down = m_menu_press = m_capture = m_close_pressed = false;
  ui_parent::cancel_input();
}

void ui_form::set_docked(bool docked)
{
  m_docked = docked;
  if (docked)
  {
    set_selected(false);
    m_resizing = false;
  }
}

void ui_form::set_draw_cursor(bool draw) { m_draw_cursor = draw; }
bool ui_form::wants_mouse() const { return m_inside || m_capture || m_menu_owner || m_menu_press; }
bool ui_form::wants_keyboard() const { return m_focus_owner || m_menu_owner; }

bool ui_form::popup_hit(const ui_mouse& mouse) const
{
  return (m_menu_owner && (UI_IN_AREA(mouse, m_menu_area))) || (m_focus_owner && m_focus_owner->popup_hit(mouse));
}

void ui_form::keyboard_input(ui_input& input)
{
  if (input.key == ui_key_tab && (!m_focus_owner || !m_focus_owner->accepts_tab()))
  {
    auto order = focus_order();
    if (order.empty())
      return;
    auto it = std::find(order.begin(), order.end(), m_focus_owner);
    auto index = static_cast<std::size_t>(it - order.begin());
    if (input.shift)
      index = index == 0 ? order.size() - 1 : index - 1;
    else
      index = it == order.end() ? 0 : (index + 1) % order.size();
    auto target = order[index];
    m_keyboard_focus = true;
    update_focus(target);
    for (auto p = target->get_parent(); p; p = p->get_parent())
      if (auto parent = dynamic_cast<ui_parent*>(p))
        parent->reveal(*target);
    input.handled = true;
  }
  else if (auto target = m_focus_owner)
  {
    target->input(input);
    if (!input.handled && input.key == ui_key_escape)
      clear_focus();
    input.handled = true;
  }
}

float ui_form::menu_row_height() const
{
  auto style = get_style();
  return max_float(style->m_control_height, style->line_height(style->m_font)) + style->m_padding;
}

bool ui_form::menu_input(ui_input& input, bool left, bool right)
{
  if (right && m_hover_owner && !m_hover_owner->m_menu.empty())
  {
    auto target = m_hover_owner;
    clear_focus();
    auto style = get_style();
    float width = 0.f;
    for (const auto& item : target->m_menu)
      width = max_float(width, style->measure_text(item.first.c_str(), style->m_font));
    width += style->m_padding * 4.f;
    auto height = menu_row_height() * target->m_menu.size();
    auto bounds = get_dimensions();
    auto x = std::fmax(bounds.m_x, std::fmin(input.mouse.pos_x, bounds.m_x + bounds.m_w - width));
    auto y = std::fmax(bounds.m_y, std::fmin(input.mouse.pos_y, bounds.m_y + bounds.m_h - height));
    m_menu_area = {x, y, width, height};
    m_menu_index = 0;
    m_menu_owner = target;
    return true;
  }
  if (!m_menu_owner)
    return false;
  auto count = static_cast<int>(m_menu_owner->m_menu.size());
  bool inside = UI_IN_AREA(input.mouse, m_menu_area);
  if (input.key == ui_key_up || input.key == ui_key_down)
    m_menu_index = (m_menu_index + (input.key == ui_key_down ? 1 : count - 1)) % count;
  else if (!input.keyboard() && inside)
    m_menu_index = static_cast<int>((input.mouse.pos_y - m_menu_area.m_y) / menu_row_height());
  if (left || input.key == ui_key_enter)
  {
    auto owner = std::move(m_menu_owner);
    m_menu_press = left;
    if ((inside || !left) && m_menu_index >= 0 && m_menu_index < count)
    {
      auto action = owner->m_menu[m_menu_index].second;
      action();
    }
  }
  else if (right || input.key == ui_key_escape)
    m_menu_owner.reset();
  return true;
}

void ui_form::input(ui_input& input)
{
  if (input.focus_lost)
    return cancel_input();
  auto style = get_style();
  if (!style || !get_visible() || !get_enabled() || input.handled)
    return;
  if (input.keyboard())
  {
    if (menu_input(input, false, false))
      input.handled = true;
    else
      keyboard_input(input);
    return;
  }
  set_input(input);
  auto area = get_dimensions();
  auto fresh_press = take_fresh_press(input);
  auto right = input.mouse.buttons[ui_button_right] && !m_right_down;
  m_right_down = input.mouse.buttons[ui_button_right];
  auto in_popup = m_focus_owner && m_focus_owner->popup_hit(input.mouse);
  m_inside = (UI_IN_AREA(input.mouse, area)) || in_popup;
  if (!m_menu_owner)
    update_hover(in_popup ? m_focus_owner : m_inside ? pointer_target(*this, input.mouse) : nullptr);
  if (!input.mouse.buttons[ui_button_left])
    m_capture = false;
  if (m_menu_press || menu_input(input, fresh_press, right))
  {
    if (!input.mouse.buttons[ui_button_left])
      m_menu_press = false;
    input.handled = true;
    return;
  }
  if (fresh_press)
  {
    m_keyboard_focus = false;
    m_capture = m_inside;
    update_focus(m_hover_owner && m_hover_owner->get_focusable() ? m_hover_owner : nullptr);
  }
  if (fresh_press && !in_popup && close_hit(input.mouse))
    m_close_pressed = true;
  if (m_close_pressed)
  {
    input.handled = true;
    if (!input.mouse.buttons[ui_button_left])
    {
      m_close_pressed = false;
      if (close_hit(input.mouse))
        set_visible(false);
    }
    return;
  }
  if (!m_docked && !in_popup)
  {
    auto draggable_area = get_dimensions();
    draggable_area.m_h = m_title_height;
    auto grip_area = get_resize_grip_area(get_dimensions(), style);

    if (!input.mouse.buttons[ui_button_left])
    {
      set_selected(false);
      m_resizing = false;
    }
    else if (style->m_window_resize_enabled && m_resizing)
    {
      input.handled = true;
      return;
    }
    else if (get_selected())
    {
      // Keep the title bar drag captured until release.
      //
      input.handled = true;
      return;
    }
    else if (fresh_press && style->m_window_resize_enabled && UI_IN_AREA(input.mouse, grip_area))
    {
      auto dimensions = get_dimensions();
      m_resizing = true;
      m_resize_anchor_x = (dimensions.m_x + dimensions.m_w) - input.mouse.pos_x;
      m_resize_anchor_y = (dimensions.m_y + dimensions.m_h) - input.mouse.pos_y;
      set_selected(false);
      input.handled = true;
      return;
    }

    else if (fresh_press && UI_IN_AREA(input.mouse, draggable_area))
    {
      set_selected(true);
      input.handled = true;
      return;
    }
  }

  if (in_popup && m_focus_owner)
  {
    auto popup = m_focus_owner;
    popup->input(input);
  }
  else
    input_children(input);
}

void ui_form::render_overlays(ui_draw& draw)
{
  auto style = get_style();
  if (m_keyboard_focus && m_focus_owner)
  {
    auto area = m_focus_owner->hit_area();
    auto y = area.m_y + area.m_h - 1.f;
    draw.draw_line(area.m_x, y, area.m_x + area.m_w - style->m_padding, y, style->m_accent);
  }
  if (m_menu_owner)
  {
    auto row = m_menu_area;
    row.m_h = menu_row_height();
    int index = 0;
    for (const auto& item : m_menu_owner->m_menu)
    {
      draw.draw_rectangle(row, index++ == m_menu_index ? style->m_accent : style->m_foreground);
      draw.draw_text(item.first.c_str(), row.m_x + style->m_padding, row.m_y, style->m_text, style->m_font, row.m_h);
      row.m_y += row.m_h;
    }
  }
  else if (m_hover_owner && !m_capture && !m_hover_owner->m_tooltip.empty() &&
           std::chrono::steady_clock::now() - m_hover_start >= std::chrono::milliseconds(350))
  {
    auto text = m_hover_owner->m_tooltip.c_str();
    auto bounds = get_dimensions();
    auto width = draw.measure_text(text, style->m_font) + style->m_padding * 2.f;
    auto height = menu_row_height();
    auto x = std::fmax(bounds.m_x, std::fmin(bounds.m_x + bounds.m_w - width, m_mouse.pos_x + 12.f));
    auto y = m_mouse.pos_y + 22.f;
    if (y + height > bounds.m_y + bounds.m_h)
      y = m_mouse.pos_y - height - 4.f;
    draw.draw_rectangle({x, y, width, height}, style->m_foreground);
    draw.draw_text(text, x + style->m_padding, y, style->m_text, style->m_font, height);
  }
}

void ui_form::render(std::shared_ptr<ui_draw> draw_ptr)
{
  auto style = get_style();
  auto dimensions = get_dimensions();
  if (!get_visible() || !style)
    return;
  if (!get_enabled())
    draw_ptr->begin_disabled(style->m_background);
  auto window_radius = rounded_rect_radius(dimensions, style->m_window_rounding);

  // background
  if (style->m_window_rounding_enabled)
    draw_rounded_rect_with_radius(draw_ptr, dimensions, style->m_background, window_radius, false);
  else
    draw_ptr->draw_rectangle(dimensions, style->m_background);

  // text area
  auto text_dimension = dimensions;
  text_dimension.m_h = m_title_height;

  if (style->m_window_rounding_enabled)
    draw_rounded_rect_with_radius(draw_ptr, text_dimension, style->m_foreground, window_radius, true);
  else
    draw_ptr->draw_rectangle(text_dimension, style->m_foreground);

  // Inset the title by one padding from the window edge (matching the tab
  // text). Rounded windows push it in a little further to clear the corner.
  auto title_x = dimensions.m_x + style->m_padding;

  if (style->m_window_rounding_enabled)
    title_x += window_radius * 0.5f;

  if (m_closable)
  {
    auto button = close_area();
    auto cx = button.m_x + button.m_w * 0.5f;
    auto cy = button.m_y + button.m_h * 0.5f;
    auto radius = button.m_h * 0.2f;
    auto hovered = m_inside && close_hit(m_mouse);
    if (hovered)
      draw_ptr->draw_rectangle(button, m_close_pressed ? style->m_border : style->m_accent);
    auto color = hovered ? ui_color(255, 255, 255, 255) : style->m_text;
    draw_ptr->draw_line(cx - radius, cy - radius, cx + radius, cy + radius, color);
    draw_ptr->draw_line(cx - radius, cy + radius, cx + radius, cy - radius, color);
    text_dimension.m_w -= button.m_w;
    draw_ptr->push_clip(text_dimension);
  }
  draw_ptr->draw_text(m_title, title_x, dimensions.m_y, style->m_accent, get_font(*style), m_title_height);
  if (m_closable)
    draw_ptr->pop_clip();

  render_children(draw_ptr, false);

  if (!m_docked && style->m_window_resize_enabled)
  {
    auto grip_area = get_resize_grip_area(dimensions, style);

    if (m_resizing || (UI_IN_AREA(m_mouse, grip_area)))
      draw_resize_grip(draw_ptr, grip_area, style->m_accent);
  }

  render_overlays(*draw_ptr);
  if (!get_enabled())
    draw_ptr->end_disabled();
  if (m_draw_cursor && style->m_hide_os_cursor)
    draw_cursor(draw_ptr, m_mouse.pos_x, m_mouse.pos_y, style->m_accent);
}
