#include "ui_object.h"
#include "ui_form.h"

ui_object::ui_object()
{
  m_input = {};
  m_dynamic = false;
  m_autofill = false;
  m_is_tab = false;
  m_is_col = false;
  m_is_group = false;
  m_render_last = false;
  m_selected = false;
  m_mouse_was_down = false;
}

bool ui_object::take_fresh_press(ui_input& input)
{
  if (!input.mouse.buttons[ui_button_left])
  {
    m_mouse_was_down = false;
    return false;
  }

  auto fresh = !m_mouse_was_down;
  m_mouse_was_down = true;

  return fresh;
}

void ui_object::set_dynamic(bool dynamic)
{
  if (m_dynamic != dynamic)
    invalidate_layout();
  m_dynamic = dynamic;
}

bool ui_object::get_autofill()
{
  if (m_dynamic)
    return m_autofill;

  return false;
}

void ui_object::set_autofill(bool autofill)
{
  if (m_autofill != autofill)
    invalidate_layout();
  m_autofill = autofill;
}

bool ui_object::get_render_last()
{
  return m_render_last;
}

void ui_object::set_render_last(bool render_last)
{
  m_render_last = render_last;
}

bool ui_object::get_selected() const
{
  return m_selected;
}

void ui_object::set_selected(bool selected)
{
  if (m_is_tab && m_selected != selected)
    invalidate_layout();
  m_selected = selected;
}

bool ui_object::get_is_tab()
{
  return m_is_tab;
}

void ui_object::set_is_tab(bool is_tab)
{
  m_is_tab = is_tab;
}

bool ui_object::get_is_group()
{
  return m_is_group;
}

void ui_object::set_is_group(bool is_group)
{
  m_is_group = is_group;
}

bool ui_object::get_is_col()
{
  return m_is_col;
}

void ui_object::set_is_col(bool is_col)
{
  m_is_col = is_col;
}

bool ui_object::get_dynamic()
{
  return m_dynamic;
}

ui_dimension ui_object::get_dimensions() const
{
  return m_dimensions;
}

static bool same_bounds(const ui_dimension& a, const ui_dimension& b)
{
  return a.m_x == b.m_x && a.m_y == b.m_y && a.m_w == b.m_w && a.m_h == b.m_h;
}

void ui_object::set_dimensions(ui_dimension dimension)
{
  if (!same_bounds(m_dimensions, dimension))
  {
    m_dimensions = dimension;
    m_layout_dirty = true;
  }
}

ui_dimension ui_object::get_parent_dimensions() const
{
  return m_parent_dimensions;
}

void ui_object::set_parent_dimensions(ui_dimension dimension)
{
  if (!same_bounds(m_parent_dimensions, dimension))
  {
    m_parent_dimensions = dimension;
    m_layout_dirty = true;
  }
}

std::shared_ptr<ui_style> ui_object::get_style() const
{
  return m_style;
}

void ui_object::set_style(std::shared_ptr<ui_style> style)
{
  if (m_style != style)
  {
    m_style = std::move(style);
    m_layout_dirty = true;
  }
}

ui_font ui_object::get_font(const ui_style& style) const
{
  auto body = style.m_font.resolve({"Tahoma", 13});
  return m_font.resolve((style.*m_font_role).resolve(body));
}

float ui_object::get_row_height(const ui_style& style) const
{
  auto height = style.line_height(get_font(style));
  return height > style.m_control_height ? height : style.m_control_height;
}

const ui_input& ui_object::get_input() const
{
  return m_input;
}

void ui_object::set_input(const ui_input& input)
{
  m_input = input;
}

ui_form* ui_object::form()
{
  auto root = this;
  while (root->m_parent)
    root = root->m_parent;
  return dynamic_cast<ui_form*>(root);
}

void ui_object::invalidate_layout()
{
  for (auto node = this; node; node = node->m_parent)
    node->m_layout_dirty = true;
}

void ui_object::set_parent(ui_object* parent)
{
  if (m_parent == parent)
    return;
  if (m_parent)
  {
    invalidate_layout();
    cancel_input();
  }
  m_parent = parent;
  invalidate_layout();
}

void ui_object::set_visible(bool visible)
{
  if (m_visible == visible)
    return;
  m_visible = visible;
  invalidate_layout();
  if (!visible)
    cancel_input();
}

void ui_object::set_enabled(bool enabled)
{
  if (m_enabled == enabled)
    return;
  m_enabled = enabled;
  if (!enabled)
    cancel_input();
}

void ui_object::cancel_input()
{
  m_mouse_was_down = false;
  if (auto root = form())
    root->forget(*this);
}

void ui_object::focus()
{
  if (m_focusable)
    if (auto root = form())
      root->focus_control(this);
}

void ui_object::blur()
{
  if (m_focused)
    if (auto root = form())
      root->focus_control(nullptr);
}

ui_dimension ui_object::hit_area()
{
  return get_dimensions();
}

void ui_object::notify_change()
{
  if (m_change)
    m_change();
}

void ui_object::notify_enter()
{
  if (m_enter)
    m_enter();
}

float ui_object::get_min_width(std::shared_ptr<ui_style> style)
{
  // Labeled rows (slider, dropdown, checkbox, ...) reserve 100px for the
  // label; leave at least a label plus a workable field.
  (void)style;
  return 160.f;
}

