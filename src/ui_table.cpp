#include "ui_table.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace
{
  const float lane = 10.f;
  const float minimum_column = 32.f;

  float clamp_scroll(float offset, float limit)
  {
    return std::fmax(0.f, std::fmin(offset, limit));
  }

  bool inside(const ui_mouse& mouse, ui_dimension area)
  {
    return mouse.pos_x >= area.m_x && mouse.pos_x < area.m_x + area.m_w &&
      mouse.pos_y >= area.m_y && mouse.pos_y < area.m_y + area.m_h;
  }

  struct scrollbar
  {
    ui_dimension track, thumb;
    float limit = 0.f, travel = 0.f;

    void layout(ui_dimension body, bool vertical, float maximum, float offset)
    {
      limit = maximum;
      if (limit <= 0.f)
        return;

      float length = vertical ? body.m_h : body.m_w;
      float size = std::fmin(length, std::fmax(14.f, length * length / (length + limit)));
      travel = length - size;
      float start = travel * (offset / limit);
      if (vertical)
      {
        track = {body.m_x + body.m_w, body.m_y, lane, length};
        thumb = {track.m_x + 2.f, track.m_y + start, lane - 4.f, size};
      }
      else
      {
        track = {body.m_x, body.m_y + body.m_h, length, lane};
        thumb = {track.m_x + start, track.m_y + 2.f, size, lane - 4.f};
      }
    }
  };
}

ui_row_range::ui_row_range(int count, float row_height, float viewport_height, float scroll_y)
  : m_count(count), m_row(row_height), m_height(viewport_height)
{
  if (count <= 0 || m_row <= 0.f || m_height <= 0.f)
    return;

  max_scroll = std::fmax(0.f, count * m_row - m_height);
  scroll = clamp_scroll(scroll_y, max_scroll);
  first = static_cast<int>(std::fmin(count, std::floor(double(scroll) / m_row)));
  last = static_cast<int>(std::fmin(count, std::ceil((double(scroll) + m_height) / m_row)));
}

int ui_row_range::at(float local_y) const
{
  if (local_y < 0.f || local_y >= m_height || first == last)
    return -1;
  double index = (double(scroll) + local_y) / m_row;
  return index < m_count ? static_cast<int>(index) : -1;
}

float ui_row_range::reveal(int row) const
{
  if (row < 0 || row >= m_count || first == last)
    return scroll;
  float top = row * m_row;
  if (top < scroll || m_height <= m_row)
    return top;
  return std::fmax(scroll, top + m_row - m_height);
}

struct ui_row_view::geometry
{
  ui_dimension frame, body;
  float row = 0.f, left = 0.f;
  ui_row_range rows = {0, 0.f, 0.f, 0.f};
  scrollbar bars[2];

  ui_dimension item(int index) const
  {
    float top = index < 0 ? frame.m_y : body.m_y + (index * row - rows.scroll);
    return {left, top, body.m_w, row};
  }
};

ui_row_view::ui_row_view(float height, bool header) : m_height(height), m_header(header)
{
  set_focusable(true);
}

float ui_row_view::item_height(const ui_style& style) const
{
  return std::ceil(ui_object::get_row_height(style) + style.m_padding);
}

float ui_row_view::get_row_height(const ui_style& style) const
{
  float row = item_height(style);
  return std::fmax(m_height, m_header ? row * 2.f + lane : row);
}

float ui_row_view::get_min_width(std::shared_ptr<ui_style> style)
{
  return item_height(*style) * 4.f + lane + style->m_padding;
}

bool ui_row_view::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  return true;
}

void ui_row_view::reset_scroll()
{
  m_scroll[0] = m_scroll[1] = 0.f;
  m_reveal = false;
  m_drag_axis = -1;
}

void ui_row_view::cancel_input()
{
  m_drag_axis = -1;
  ui_control::cancel_input();
}

ui_row_view::geometry ui_row_view::arrange(const ui_style& style)
{
  geometry view;
  view.frame = get_dimensions();
  view.frame.m_w = std::fmax(0.f, view.frame.m_w - style.m_padding);
  view.body = view.frame;
  view.row = item_height(style);
  if (m_header)
  {
    view.body.m_y += view.row;
    view.body.m_h -= view.row;
  }

  int count = visible_count();
  float content_height = count * view.row;
  float reserve = content_height > view.body.m_h ? lane : 0.f;
  if (m_content_width > view.body.m_w - reserve && m_content_width > 0.f)
    view.body.m_h -= lane;
  if (content_height > view.body.m_h)
    view.body.m_w = std::fmax(0.f, view.body.m_w - lane);
  view.body.m_h = std::fmax(0.f, view.body.m_h);
  view.rows = {count, view.row, view.body.m_h, m_scroll[1]};
  if (m_reveal && view.body.m_h > 0.f)
  {
    view.rows = {count, view.row, view.body.m_h, view.rows.reveal(current_index())};
    m_reveal = false;
  }
  float right = std::fmax(0.f, m_content_width - view.body.m_w);
  m_scroll[0] = clamp_scroll(m_scroll[0], right);
  m_scroll[1] = view.rows.scroll;
  view.left = view.body.m_x - m_scroll[0];
  view.bars[0].layout(view.body, false, right, m_scroll[0]);
  view.bars[1].layout(view.body, true, view.rows.max_scroll, m_scroll[1]);
  return view;
}

void ui_row_view::input(ui_input& input)
{
  if (input.focus_lost)
  {
    cancel_input();
    return;
  }
  auto style = get_style();
  if (!style || input.handled)
    return;

  auto view = arrange(*style);
  if (input.keyboard())
  {
    if (input.key == ui_key_left || input.key == ui_key_right)
    {
      float delta = input.key == ui_key_left ? -view.row : view.row;
      float next = clamp_scroll(m_scroll[0] + delta, view.bars[0].limit);
      input.handled = next != m_scroll[0];
      m_scroll[0] = next;
      return;
    }
    int count = visible_count();
    if (!count)
      return;
    int selected = current_index();
    int page = (std::max)(1, static_cast<int>(view.body.m_h / view.row));
    int next;
    switch (input.key)
    {
    case ui_key_home: next = 0; break;
    case ui_key_end: next = count - 1; break;
    case ui_key_up: next = selected < 0 ? view.rows.last - 1 : selected - 1; break;
    case ui_key_down: next = selected < 0 ? view.rows.first : selected + 1; break;
    case ui_key_page_up: next = selected < 0 ? view.rows.first : selected - page; break;
    case ui_key_page_down: next = selected < 0 ? view.rows.last - 1 : selected + (std::min)(count - 1 - selected, page); break;
    case ui_key_enter:
      if (selected >= 0)
      {
        input.handled = true;
        notify_enter();
      }
      return;
    default: return;
    }
    input.handled = true;
    select_index((std::max)(0, (std::min)(count - 1, next)));
    return;
  }

  m_mouse = input.mouse;
  bool fresh = take_fresh_press(input);
  if (!m_mouse.buttons[ui_button_left])
    m_drag_axis = -1;

  if (fresh)
  {
    for (int axis = 0; axis < 2; ++axis)
    {
      const auto& bar = view.bars[axis];
      if (!inside(m_mouse, bar.track))
        continue;
      float grab = axis ? m_mouse.pos_y - bar.thumb.m_y : m_mouse.pos_x - bar.thumb.m_x;
      float size = axis ? bar.thumb.m_h : bar.thumb.m_w;
      m_grab = grab >= 0.f && grab < size ? grab : size * .5f;
      m_drag_axis = axis;
    }
  }
  if (m_drag_axis >= 0)
  {
    const auto& bar = view.bars[m_drag_axis];
    float pos = m_drag_axis ? m_mouse.pos_y - bar.track.m_y : m_mouse.pos_x - bar.track.m_x;
    if (bar.travel > 0.f)
      m_scroll[m_drag_axis] = clamp_scroll((pos - m_grab) / bar.travel * bar.limit, bar.limit);
    input.handled = true;
    return;
  }
  if (!inside(m_mouse, view.frame))
    return;
  if (m_mouse.wheel_delta != 0.f)
  {
    int axis = input.shift && view.bars[0].limit > 0.f ? 0 : 1;
    float next = clamp_scroll(m_scroll[axis] - m_mouse.wheel_delta, view.bars[axis].limit);
    input.handled = next != m_scroll[axis];
    m_scroll[axis] = next;
    return;
  }
  if (!fresh || m_mouse.pos_x >= view.body.m_x + view.body.m_w)
    return;
  int index = view.rows.at(m_mouse.pos_y - view.body.m_y);
  if (index >= 0 || (m_header && m_mouse.pos_y < view.body.m_y))
  {
    input.handled = true;
    press(index, view.item(index), m_mouse);
  }
}

void ui_row_view::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style)
    return;
  auto view = arrange(*style);
  draw->push_clip(view.frame);
  draw->draw_rectangle(view.frame, style->m_foreground);
  if (m_header)
  {
    ui_dimension header(view.body.m_x, view.frame.m_y, view.body.m_w, view.row);
    draw->push_clip(header);
    draw->draw_rectangle(header, style->text_tint(.14f));
    draw_row(*draw, *style, view.item(-1), -1);
    draw->pop_clip();
  }

  draw->push_clip(view.body);
  ui_dimension clip;
  draw->get_clip(clip);
  int selected = current_index();
  int hover = get_hovered() && inside(m_mouse, view.body) ? view.rows.at(m_mouse.pos_y - view.body.m_y) : -1;
  for (int i = view.rows.first; i < view.rows.last && clip.m_w > 0.f && clip.m_h > 0.f; ++i)
  {
    auto area = view.item(i);
    if (area.m_y >= clip.m_y + clip.m_h)
      break;
    if (area.m_y + area.m_h <= clip.m_y)
      continue;
    ui_dimension band(view.body.m_x, area.m_y, area.m_w, area.m_h);
    if (i == selected || i == hover || i % 2)
      draw->draw_rectangle(band, style->text_tint(i == selected ? .23f : i == hover ? .12f : .045f));
    if (i == selected)
    {
      band.m_w = 3.f;
      draw->draw_rectangle(band, style->m_accent);
    }
    draw_row(*draw, *style, area, i);
  }
  draw->pop_clip();
  for (int axis = 0; axis < 2; ++axis)
  {
    const auto& bar = view.bars[axis];
    if (bar.limit <= 0.f)
      continue;
    draw->draw_rectangle(bar.track, style->m_background);
    draw->draw_rectangle(bar.thumb, axis == m_drag_axis ? style->m_accent : style->text_tint(.45f));
  }
  draw->pop_clip();
}

ui_table::ui_table(std::vector<ui_table_column> columns, int rows, cell_fn text, float height)
  : ui_row_view(height, !columns.empty()), m_columns(std::move(columns)),
    m_count((std::max)(0, rows)), m_text(std::move(text))
{
  for (auto& column : m_columns)
  {
    column.width = std::fmax(minimum_column, column.width);
    m_content_width += column.width;
  }
}

ui_list::ui_list(int rows, std::function<std::string(int)> text, float height)
  : ui_table({}, rows, [text](int row, int) { return text(row); }, height)
{
}

int ui_table::source_row(int display) const
{
  if (display < 0 || display >= m_count)
    return -1;
  return m_order.empty() ? display : m_order[display];
}

void ui_table::select_index(int index)
{
  bool changed = index != m_current;
  m_current = index;
  reveal_selection();
  if (changed)
    notify_change();
}

void ui_table::select_row(int source)
{
  if (source < -1 || source >= m_count)
    return;
  int index = source;
  if (!m_order.empty() && source != -1)
    index = static_cast<int>(std::find(m_order.begin(), m_order.end(), source) - m_order.begin());
  select_index(index);
}

void ui_table::rebuild_order(int selected)
{
  if (m_sort < 0)
    m_order.clear();
  else
  {
    m_order.resize(m_count);
    std::iota(m_order.begin(), m_order.end(), 0);
    std::vector<std::string> keys;
    if (!m_less)
    {
      keys.reserve(m_count);
      for (int row = 0; row < m_count; ++row)
        keys.push_back(m_text(row, m_sort));
    }
    std::stable_sort(m_order.begin(), m_order.end(), [&](int a, int b)
    {
      if (!m_ascending)
        std::swap(a, b);
      return m_less ? m_less(a, b, m_sort) : keys[a] < keys[b];
    });
  }
  if (selected >= m_count)
    select_index(-1);
  else if (selected >= 0)
  {
    m_current = m_order.empty() ? selected : static_cast<int>(std::find(m_order.begin(), m_order.end(), selected) - m_order.begin());
    reveal_selection();
  }
}

void ui_table::set_row_count(int rows)
{
  rows = (std::max)(0, rows);
  if (rows == m_count)
    return;
  int selected = selected_row();
  m_count = rows;
  rebuild_order(selected);
  if (!m_count)
    reset_scroll();
}

void ui_table::set_compare(compare_fn less)
{
  m_less = std::move(less);
  if (m_sort >= 0)
    rebuild_order(selected_row());
}

void ui_table::sort_by(int column, bool ascending)
{
  if (column < -1 || column >= (m_columns.empty() ? 1 : static_cast<int>(m_columns.size())))
    return;
  m_sort = column;
  m_ascending = ascending;
  rebuild_order(selected_row());
}

float ui_table::column_width(int column) const
{
  return column >= 0 && column < static_cast<int>(m_columns.size()) ? m_columns[column].width : 0.f;
}

void ui_table::set_column_width(int column, float width)
{
  if (column < 0 || column >= static_cast<int>(m_columns.size()))
    return;
  width = std::fmax(minimum_column, width);
  m_content_width += width - m_columns[column].width;
  m_columns[column].width = width;
}

void ui_table::cancel_input()
{
  m_resize = -1;
  ui_row_view::cancel_input();
}

void ui_table::input(ui_input& input)
{
  if (m_resize >= 0 && !input.keyboard() && !input.focus_lost)
  {
    if (input.mouse.buttons[ui_button_left])
    {
      set_column_width(m_resize, input.mouse.pos_x - m_resize_origin);
      input.handled = true;
      return;
    }
    m_resize = -1;
  }
  ui_row_view::input(input);
}

void ui_table::press(int index, ui_dimension area, const ui_mouse& mouse)
{
  if (index >= 0)
  {
    select_index(index);
    return;
  }
  float edge = area.m_x;
  for (int col = 0; col < static_cast<int>(m_columns.size()); ++col)
  {
    edge += m_columns[col].width;
    if (std::fabs(mouse.pos_x - edge) <= 4.f)
    {
      m_resize = col;
      m_resize_origin = mouse.pos_x - m_columns[col].width;
      return;
    }
    if (mouse.pos_x < edge)
    {
      sort_by(col, col != m_sort || !m_ascending);
      return;
    }
  }
}

void ui_table::draw_row(ui_draw& draw, const ui_style& style, ui_dimension area, int index) const
{
  auto font = get_font(style);
  float pad = style.m_padding;
  int source = source_row(index);
  if (m_columns.empty())
  {
    draw.draw_text(m_text(source, 0).c_str(), area.m_x + pad, area.m_y, style.m_text, font, area.m_h);
    return;
  }
  ui_dimension clip;
  draw.get_clip(clip);
  float x = area.m_x;
  for (int col = 0; col < static_cast<int>(m_columns.size()) && x < clip.m_x + clip.m_w; ++col)
  {
    const auto& column = m_columns[col];
    float left = x;
    x += column.width;
    if (x <= clip.m_x)
      continue;
    bool sorted = index < 0 && m_sort == col;
    float right = x - (sorted ? area.m_h : pad);
    if (left + pad < clip.m_x + clip.m_w && right > clip.m_x)
    {
      draw.push_clip({left + pad, area.m_y, right - left - pad, area.m_h});
      if (index < 0)
        draw.draw_text(column.title.c_str(), left + pad, area.m_y, style.m_text, font, area.m_h);
      else
        draw.draw_text(m_text(source, col).c_str(), left + pad, area.m_y, style.m_text, font, area.m_h);
      draw.pop_clip();
    }
    if (sorted)
      draw.draw_chevron({right, area.m_y, area.m_h, area.m_h}, m_ascending, style.m_accent);
    if (index < 0)
      draw.draw_rectangle({x - 1.f, area.m_y, 1.f, area.m_h}, col == m_resize ? style.m_accent : style.text_tint(.4f));
  }
}
