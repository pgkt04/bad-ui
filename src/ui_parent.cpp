#include "ui_parent.h"
#include "ui_tab.h"

ui_parent::~ui_parent()
{
  while (!m_children.empty())
  {
    auto child = std::move(m_children.back());
    m_children.pop_back();
    child->set_parent(nullptr);
  }
}

void ui_parent::push(std::shared_ptr<ui_object> object)
{
  add_child(std::move(object));
}

void ui_parent::add_child(std::shared_ptr<ui_object> object)
{
  if (!object || object->get_parent())
    return;
  for (ui_object* ancestor = this; ancestor; ancestor = ancestor->get_parent())
    if (ancestor == object.get())
      return;

  m_children.push_back(std::move(object));
  ++m_generation;
  m_children.back()->set_parent(this);
}

bool ui_parent::remove(ui_object& child)
{
  for (auto it = m_children.begin(); it != m_children.end(); ++it)
  {
    if (it->get() != &child)
      continue;

    auto retained = std::move(*it);
    m_children.erase(it);
    ++m_generation;
    if (m_last_tab == &child)
      m_last_tab = nullptr;
    retained->set_parent(nullptr);
    return true;
  }
  return false;
}

const std::vector<std::shared_ptr<ui_object>>& ui_parent::get_children() const
{
  return m_children;
}

bool ui_parent::get_scroll_enabled()
{
  return m_scroll_enabled;
}

void ui_parent::set_scroll_enabled(bool enabled)
{
  if (m_scroll_enabled == enabled)
    return;

  m_scroll_enabled = enabled;
  if (!enabled)
  {
    m_scroll_offset = 0.f;
    m_scroll_dragging = false;
    m_scroll_lane_active = false;
    m_pending_reveal.reset();
  }
  invalidate_layout();
}

static float nonnegative(float value)
{
  return value > 0.f ? value : 0.f;
}

static float clamp_scroll_value(float value, float max_value)
{
  return value > max_value ? max_value : nonnegative(value);
}

bool ui_parent::scroll_to(float offset, float maximum)
{
  auto value = clamp_scroll_value(offset, maximum);
  if (m_scroll_offset == value)
    return false;
  m_scroll_offset = value;
  invalidate_layout();
  return true;
}

ui_dimension ui_parent::content_area() const
{
  return get_dimensions();
}

void ui_parent::reveal(ui_object& child)
{
  if (!m_scroll_enabled)
    return;

  auto target = child.hit_area();
  auto ancestor = child.get_parent();
  while (ancestor && ancestor != this)
  {
    if (!ancestor->get_visible() || !ancestor->children_active())
      return;
    auto parent = dynamic_cast<ui_parent*>(ancestor);
    if (parent && parent->m_scroll_lane_active)
      target = parent->content_area();
    ancestor = ancestor->get_parent();
  }
  if (!ancestor)
    return;

  if (layout_dirty() || !get_style())
  {
    if (auto owner = dynamic_cast<ui_parent*>(child.get_parent()))
      for (const auto& item : owner->get_children())
        if (item.get() == &child)
        {
          m_pending_reveal = item;
          break;
        }
    return;
  }

  if (!m_scroll_lane_active)
    return;
  auto area = content_area();
  auto top = target.m_y - area.m_y;
  auto bottom = top + target.m_h - area.m_h;
  auto delta = top < 0.f || target.m_h > area.m_h ? top : nonnegative(bottom);
  scroll_to(m_scroll_offset + delta, m_content_height - area.m_h);
}

void ui_parent::cancel_children()
{
  m_pending_reveal.reset();
  std::size_t index = 0;
  while (index < m_children.size())
  {
    auto generation = m_generation;
    auto child = m_children[index];
    child->cancel_input();
    index = generation == m_generation ? index + 1 : 0;
  }
}

void ui_parent::cancel_input()
{
  m_scroll_dragging = false;
  m_scroll_mouse_was_down = false;
  ui_object::cancel_input();
  cancel_children();
}

static bool fits_vertical(ui_dimension dimension, ui_dimension viewport)
{
  return dimension.m_y >= viewport.m_y && dimension.m_y + dimension.m_h <= viewport.m_y + viewport.m_h;
}

static bool is_child_visible(ui_object& child, ui_dimension viewport, bool allow_partial)
{
  if (!child.get_visible())
    return false;
  auto bounds = child.get_dimensions();
  if (child.get_dynamic() || allow_partial)
    return bounds.m_y + bounds.m_h >= viewport.m_y && bounds.m_y <= viewport.m_y + viewport.m_h;
  return fits_vertical(bounds, viewport);
}

static bool can_child_take_input(ui_object& child, ui_dimension viewport, const ui_mouse& mouse, bool clipped)
{
  if (!child.get_enabled() || !is_child_visible(child, viewport, clipped))
    return false;
  if (child.get_render_last() || child.popup_hit(mouse))
    return true;
  auto area = child.get_dimensions();
  if (clipped && !fits_vertical(area, viewport) && !(UI_IN_AREA(mouse, viewport)))
    return false;
  if (mouse.wheel_delta == 0.f)
    return true;
  if (child.get_is_tab() && child.get_selected())
  {
    area.m_x = viewport.m_x;
    area.m_w = viewport.m_w;
  }
  return UI_IN_AREA(mouse, area);
}

static const float scrollbar_lane = 10.f;

static ui_dimension get_scrollbar_track(ui_dimension viewport)
{
  return ui_dimension(viewport.m_x + viewport.m_w - 8.f, viewport.m_y + 2.f, 6.f, nonnegative(viewport.m_h - 4.f));
}

static ui_dimension get_scrollbar_thumb(ui_dimension track, float viewport_height, float content_height, float scroll_offset, float min_height)
{
  auto thumb_h = track.m_h * (viewport_height / content_height);
  if (thumb_h < min_height)
    thumb_h = min_height;
  if (thumb_h > track.m_h)
    thumb_h = track.m_h;

  auto max_scroll = content_height - viewport_height;
  auto thumb_y = track.m_y;
  if (max_scroll > 0.f && track.m_h > thumb_h)
    thumb_y += (track.m_h - thumb_h) * (scroll_offset / max_scroll);
  return ui_dimension(track.m_x, thumb_y, track.m_w, thumb_h);
}

void ui_parent::input_children(ui_input& input, bool allow_scroll)
{
  if (input.handled || !get_visible() || !get_enabled() || !children_active())
    return;

  auto viewport = content_area();
  auto scroll_active = allow_scroll && m_scroll_lane_active;
  auto max_scroll = nonnegative(m_content_height - viewport.m_h);
  auto down = input.mouse.buttons[ui_button_left];
  auto fresh_press = down && !m_scroll_mouse_was_down;
  m_scroll_mouse_was_down = down;
  if (!down)
    m_scroll_dragging = false;
  else if (scroll_active && max_scroll > 0.f && (fresh_press || m_scroll_dragging))
  {
    auto track = get_scrollbar_track(viewport);
    auto thumb = get_scrollbar_thumb(track, viewport.m_h, m_content_height, m_scroll_offset, get_style()->m_control_height);
    if (m_scroll_dragging)
    {
      auto range = track.m_h - thumb.m_h;
      if (range > 0.f)
        scroll_to((input.mouse.pos_y - m_scroll_drag_offset - track.m_y) / range * max_scroll, max_scroll);
      input.handled = true;
      return;
    }
    if (UI_IN_AREA(input.mouse, thumb))
    {
      m_scroll_dragging = true;
      m_scroll_drag_offset = input.mouse.pos_y - thumb.m_y;
      input.handled = true;
      return;
    }
  }

  auto generation = m_generation;
  for (bool popup : {true, false})
  {
    for (const auto& item : m_children)
    {
      if (item->get_render_last() != popup || !can_child_take_input(*item, viewport, input.mouse, scroll_active))
        continue;

      // An event may remove its recipient, or replace this entire list. Keep
      // the recipient alive and never dispatch the same event to new rows.
      auto child = item;
      child->input(input);
      if (input.handled || generation != m_generation || !get_visible() || !get_enabled() || !children_active())
        return;
    }
  }

  if (scroll_active && input.mouse.wheel_delta != 0.f && (UI_IN_AREA(input.mouse, viewport)))
    input.handled = scroll_to(m_scroll_offset - input.mouse.wheel_delta, max_scroll);
}

bool ui_parent::begin_layout(const ui_style& style, float title_height)
{
  auto key = style.layout_key();
  if (!layout_dirty() && m_layout_key == key && m_layout_title == title_height && m_layout_tab == get_tab_height())
    return false;
  m_layout_key = key;
  m_layout_title = title_height;
  m_layout_tab = get_tab_height();
  layout_clean();
  return true;
}

ui_object* ui_parent::active_tab() const
{
  ui_object* first = nullptr;
  for (const auto& child : m_children)
  {
    if (!child->get_visible() || !child->get_is_tab())
      continue;
    if (!first)
      first = child.get();
    if (child->get_selected() && child.get() != m_last_tab)
      return child.get();
  }
  if (m_last_tab && m_last_tab->get_visible() && m_last_tab->get_selected())
    return m_last_tab;
  return first;
}

void ui_parent::select_tab()
{
  auto selected = active_tab();
  if (!selected && !m_last_tab)
    return;

  std::shared_ptr<ui_object> previous;
  for (const auto& child : m_children)
  {
    if (!child->get_is_tab())
      continue;
    if (child.get() == m_last_tab && child.get() != selected)
      previous = child;
    child->set_selected(child.get() == selected);
  }
  m_last_tab = selected;
  layout_clean();
  if (previous)
    previous->cancel_input();
}

static float gap(const ui_object& child, const ui_style& style)
{
  return child.get_spacing() < 0.f ? style.m_padding : child.get_spacing();
}

struct ui_parent::measurement
{
  float height = 0.f;
  int growing = 0;
  int tabs = 0;
  float tab_header = 0.f;
  float tab_body = 0.f;
  bool grow_tab = false;
};

ui_parent::measurement ui_parent::measure_rows(const ui_style& style, bool natural, bool place) const
{
  measurement result;
  bool fixed_row = false;
  float row_height = 0.f;
  for (const auto& child : m_children)
  {
    if (!child->get_visible())
      continue;

    if (child->get_is_tab())
    {
      if (!result.tabs++)
        result.height += gap(*child, style);
      auto height = child->get_row_height(style);
      if (height > result.tab_header)
        result.tab_header = height;
      fixed_row = false;
      continue;
    }

    if (!fixed_row || child->get_dynamic() || !child->get_inline())
    {
      result.height += gap(*child, style);
      row_height = 0.f;
    }
    fixed_row = !child->get_dynamic();
    if (!fixed_row && !natural && !child->get_autofill())
    {
      ++result.growing;
      continue;
    }

    auto height = child->get_row_height(style);
    if (height > row_height)
    {
      result.height += height - row_height;
      row_height = height;
    }
    if (place)
    {
      auto bounds = child->get_dimensions();
      bounds.m_h = height;
      child->set_dimensions(bounds);
    }
  }

  if (result.tabs)
  {
    auto active = place ? m_last_tab : active_tab();
    result.grow_tab = !natural && active && !active->get_autofill();
    if (result.grow_tab)
      ++result.growing;
    else if (auto tab = dynamic_cast<ui_parent*>(active))
      result.tab_body = tab->rows_height(style) + style.m_padding;
    result.height += result.tab_header + result.tab_body;
  }
  return result;
}

float ui_parent::rows_height(const ui_style& style) const
{
  return measure_rows(style, true, false).height;
}

using children_list = std::vector<std::shared_ptr<ui_object>>;

struct row_width
{
  std::size_t end;
  float fixed = 0.f;
  float widest = 0.f;
  int fills = 0;
};

static row_width measure_width(const children_list& children, std::size_t start,
                               const std::shared_ptr<ui_style>& style, bool minimum)
{
  row_width row;
  for (row.end = start; row.end < children.size(); ++row.end)
  {
    auto& child = *children[row.end];
    if (!child.get_visible())
      continue;
    if (row.end != start)
    {
      if (!child.get_inline() || child.get_dynamic())
        break;
      row.fixed += gap(child, *style);
    }

    auto width = child.get_width();
    if (width < 0.f)
    {
      width = child.get_min_width(style);
      if (!minimum)
      {
        auto bounds = child.get_dimensions();
        bounds.m_w = width;
        child.set_dimensions(bounds);
      }
      row.fixed += width;
    }
    else if (width > 0.f)
      row.fixed += width;
    else
    {
      ++row.fills;
      if (minimum)
      {
        auto required = child.get_min_width(style);
        if (required > row.widest)
          row.widest = required;
      }
    }
  }
  return row;
}

static float place_row(const children_list& children, std::size_t& index, ui_dimension area,
                       float y, const std::shared_ptr<ui_style>& style)
{
  auto row = measure_width(children, index, style, false);
  auto x = area.m_x + style->m_padding;
  auto width = nonnegative(area.m_w - style->m_padding);
  auto scale = row.fixed > width ? width / row.fixed : 1.f;
  auto remaining = nonnegative(width - row.fixed);
  auto fill = row.fills ? remaining / row.fills : 0.f;
  if (!row.fills)
  {
    auto align = children[index]->get_alignment();
    if (align == ui_align::right)
      x += remaining;
    else if (align == ui_align::center)
      x += remaining * 0.5f;
  }

  float height = 0.f;
  auto start = index;
  for (; index < row.end; ++index)
  {
    auto& child = *children[index];
    if (!child.get_visible())
      continue;
    if (index != start)
      x += gap(child, *style) * scale;
    auto bounds = child.get_dimensions();
    auto requested = child.get_width();
    bounds.m_w = requested == 0.f ? fill : (requested < 0.f ? bounds.m_w : requested) * scale;
    bounds.m_x = x;
    bounds.m_y = y;
    child.set_parent_dimensions(area);
    child.set_dimensions(bounds);
    x += bounds.m_w;
    if (bounds.m_h > height)
      height = bounds.m_h;
  }
  return height;
}

void ui_parent::handle_relocations(std::shared_ptr<ui_style> style_ptr, float title_height)
{
  if (begin_layout(*style_ptr, title_height))
    layout_rows(style_ptr, title_height, false);
}

void ui_parent::layout_rows(const std::shared_ptr<ui_style>& style_ptr, float title_height, bool natural)
{
  select_tab();
  auto area = content_area();
  auto rows = measure_rows(*style_ptr, natural, true);
  auto padding = style_ptr->m_padding;
  auto occupied = title_height + rows.height;
  auto space = nonnegative(area.m_h - occupied - (title_height > 0.f ? padding : 0.f));
  auto share = rows.growing ? space / rows.growing : 0.f;

  // Acquire the lane when a row clips, release only when its trailing pad
  // fits too. Measure before assigning widths so a cached frame is final.
  m_content_height = occupied + padding;
  if (share > 0.f || occupied == 0.f || (!m_scroll_lane_active && occupied <= area.m_h))
    m_content_height = area.m_h;
  auto maximum = nonnegative(m_content_height - area.m_h);
  auto lane = m_scroll_enabled && maximum > 0.f;
  if (m_scroll_lane_active != lane && get_parent())
    get_parent()->invalidate_layout();
  m_scroll_lane_active = lane;
  m_scroll_offset = clamp_scroll_value(m_scroll_offset, maximum);
  if (m_scroll_lane_active)
    area.m_w = nonnegative(area.m_w - scrollbar_lane);

  auto y = area.m_y + title_height - m_scroll_offset;
  float tab_y = 0.f;
  int tab_index = 0;
  for (std::size_t i = 0; i < m_children.size();)
  {
    auto& child = *m_children[i];
    if (!child.get_visible())
    {
      ++i;
      continue;
    }
    if (child.get_is_tab())
    {
      auto height = rows.tab_header + (rows.grow_tab ? share : rows.tab_body);
      if (!tab_index)
      {
        tab_y = y + gap(child, *style_ptr);
        y = tab_y + height;
      }
      auto width = area.m_w / rows.tabs;
      child.set_parent_dimensions(area);
      child.set_dimensions(ui_dimension(area.m_x + width * tab_index++, tab_y, width, height));
      child.set_tab_height(rows.tab_header);
      ++i;
      continue;
    }

    y += gap(child, *style_ptr);
    if (!child.get_dynamic())
    {
      y += place_row(m_children, i, area, y, style_ptr);
      continue;
    }

    auto height = natural || child.get_autofill() ? child.get_dimensions().m_h : share;
    auto inset = child.get_is_group() ? 0.f : padding;
    child.set_parent_dimensions(area);
    child.set_dimensions(ui_dimension(area.m_x + inset, y, nonnegative(area.m_w - inset), height));
    y += height;
    ++i;
  }
}

void ui_parent::think_children(const std::shared_ptr<ui_style>& style)
{
  if (!children_active())
    return;
  for (std::size_t i = 0; i < m_children.size();)
  {
    auto child = m_children[i];
    if (child->get_visible())
      child->think(style);
    if (i < m_children.size() && child == m_children[i])
      ++i;
  }

  if (auto pending = m_pending_reveal.lock())
  {
    m_pending_reveal.reset();
    reveal(*pending);
  }
}

static void render_child(ui_object& child, const std::shared_ptr<ui_draw>& draw)
{
  bool disabled = !child.get_enabled();
  if (disabled)
    draw->begin_disabled(child.get_style()->m_background);
  child.render(draw);
  if (disabled)
    draw->end_disabled();
}

void ui_parent::render_children(std::shared_ptr<ui_draw> draw_ptr, bool draw_scrollbar)
{
  if (!get_visible() || !children_active())
    return;
  auto viewport = content_area();
  auto clip_children = draw_scrollbar && m_scroll_lane_active;
  if (clip_children)
    draw_ptr->push_clip(viewport);

  auto right = viewport.m_x + viewport.m_w - (clip_children ? scrollbar_lane : 0.f);
  for (const auto& child : m_children)
  {
    if (child->get_render_last() || !is_child_visible(*child, viewport, clip_children))
      continue;
    auto area = child->get_dimensions();
    auto narrow = !child->get_dynamic() && (child->get_inline() || child->get_width() != 0.f || area.m_x + area.m_w < right);
    if (narrow)
      draw_ptr->push_clip(area);
    render_child(*child, draw_ptr);
    if (narrow)
      draw_ptr->pop_clip();
  }

  if (clip_children)
    draw_ptr->pop_clip();
  for (const auto& child : m_children)
  {
    if (child->get_render_last() && is_child_visible(*child, viewport, clip_children))
      render_child(*child, draw_ptr);
  }

  if (clip_children)
    render_scrollbar(draw_ptr);
}

void ui_parent::render_scrollbar(std::shared_ptr<ui_draw> draw_ptr)
{
  auto viewport = content_area();
  if (!m_scroll_lane_active || m_content_height <= viewport.m_h || viewport.m_h <= 0.f)
    return;
  auto style = get_style();
  auto track = get_scrollbar_track(viewport);
  auto thumb = get_scrollbar_thumb(track, viewport.m_h, m_content_height, m_scroll_offset, style->m_control_height);
  draw_ptr->draw_rectangle(track, style->m_foreground);
  draw_ptr->draw_rectangle(thumb, style->m_accent);
}

float ui_parent::get_min_width(std::shared_ptr<ui_style> style)
{
  float minimum = 0.f;
  float tab_width = 60.f;
  int tabs = 0;
  auto active = active_tab();
  for (std::size_t i = 0; i < m_children.size();)
  {
    auto& child = *m_children[i];
    if (!child.get_visible())
    {
      ++i;
      continue;
    }
    float width;
    if (child.get_dynamic())
    {
      if (auto tab = dynamic_cast<ui_tab*>(&child))
      {
        ++tabs;
        auto button = tab->get_button_width(*style);
        if (button > tab_width)
          tab_width = button;
        if (tab != active)
        {
          ++i;
          continue;
        }
      }
      width = child.get_min_width(style);
      ++i;
    }
    else
    {
      auto row = measure_width(m_children, i, style, true);
      width = style->m_padding + row.fixed + row.widest * row.fills;
      i = row.end;
    }
    if (width > minimum)
      minimum = width;
  }
  if (tabs * tab_width > minimum)
    minimum = tabs * tab_width;
  return m_scroll_lane_active ? minimum + scrollbar_lane : minimum;
}
