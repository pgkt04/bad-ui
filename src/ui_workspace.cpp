#include "ui_workspace.h"
#include "ui_canvas.h"
#include "ui_section.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <locale>
#include <map>
#include <sstream>

namespace
{
  float clamp(float value, float low, float high)
  {
    return value < low ? low : value > high ? high : value;
  }

  bool contains(ui_dimension r, const ui_mouse& mouse)
  {
    return mouse.pos_x >= r.m_x && mouse.pos_x < r.m_x + r.m_w &&
      mouse.pos_y >= r.m_y && mouse.pos_y < r.m_y + r.m_h;
  }

  bool pressed(const ui_mouse& mouse)
  {
    return mouse.buttons[ui_button_left] || mouse.buttons[ui_button_right] || mouse.buttons[ui_button_middle];
  }

  bool interactive(const ui_form& form)
  {
    return form.get_visible() && form.get_enabled();
  }

  bool valid_id(const std::string& id)
  {
    return !id.empty() && id.size() <= 1024 && id.find_first_of("\r\n\0", 0, 3) == std::string::npos;
  }

  bool valid_fraction(float value)
  {
    return value >= 0.1f && value <= 0.9f;
  }

  int side(ui_dock edge)
  {
    return static_cast<int>(edge);
  }

  ui_dimension splitter(ui_dimension r, ui_dock edge, float width)
  {
    switch (edge)
    {
    case ui_dock::left: return {r.m_x + r.m_w - width, r.m_y, width, r.m_h};
    case ui_dock::right: return {r.m_x, r.m_y, width, r.m_h};
    case ui_dock::top: return {r.m_x, r.m_y + r.m_h - width, r.m_w, width};
    case ui_dock::bottom: return {r.m_x, r.m_y, r.m_w, width};
    default: return {};
    }
  }

  ui_dock nearest_edge(ui_dimension r, const ui_mouse& mouse)
  {
    float distance[] = {mouse.pos_x - r.m_x, r.m_x + r.m_w - mouse.pos_x,
      mouse.pos_y - r.m_y, r.m_y + r.m_h - mouse.pos_y};
    auto nearest = std::min_element(distance, distance + 4);
    return *nearest <= 16.f ? static_cast<ui_dock>(nearest - distance) : ui_dock::floating;
  }

  ui_color faded(ui_color color, float alpha)
  {
    color.m_a *= alpha;
    return color;
  }
}

void ui_hud::metric(const char* label, const char* value)
{
  if (!label || !*label || !value)
    return;
  for (auto& row : m_metrics)
  {
    if (row.first == label)
    {
      if (row.second != value)
        row.second = value;
      return;
    }
  }
  m_metrics.emplace_back(label, value);
}

void ui_hud::toast(const char* text, float seconds)
{
  if (!text || !*text || !(seconds > 0.f) || !std::isfinite(seconds))
    return;
  if (m_messages.size() == 5)
    m_messages.erase(m_messages.begin());
  m_messages.push_back({text, seconds});
}

void ui_hud::tick(float seconds)
{
  if (m_messages.empty() || !(seconds > 0.f))
    return;
  for (auto& message : m_messages)
    message.remaining -= seconds;
  m_messages.erase(std::remove_if(m_messages.begin(), m_messages.end(),
    [](const message& item) { return item.remaining <= 0.f; }), m_messages.end());
}

void ui_hud::render(ui_draw& draw, const ui_style& style, ui_dimension bounds) const
{
  if (m_metrics.empty() && m_messages.empty())
    return;
  auto font = style.m_font.resolve({"Tahoma", 13});
  auto pad = style.m_padding;
  auto right = bounds.m_x + bounds.m_w - pad;
  auto top = bounds.m_y + pad;
  auto width = bounds.m_w - pad * 2.f;
  if (width <= 0.f)
    return;
  draw.push_clip(bounds);
  if (!m_metrics.empty())
  {
    auto value_font = style.m_value_font.resolve(font);
    auto height = (std::max)(draw.line_height(font), draw.line_height(value_font));
    float labels = 0.f, values = 0.f;
    for (const auto& row : m_metrics)
    {
      labels = (std::max)(labels, draw.measure_text(row.first.c_str(), font));
      values = (std::max)(values, draw.measure_text(row.second.c_str(), value_font));
    }
    auto w = (std::min)(width, labels + values + pad * 4.f);
    ui_dimension box(right - w, top, w, height * m_metrics.size() + pad * 2.f);
    draw.draw_rectangle(box, faded(style.m_background, 0.78f));
    draw.push_clip(box);
    auto y = top + pad;
    for (const auto& row : m_metrics)
    {
      draw.draw_text(row.first.c_str(), box.m_x + pad, y, style.m_text, font, height);
      draw.draw_text(row.second.c_str(), box.m_x + labels + pad * 3.f, y, style.m_accent, value_font, height);
      y += height;
    }
    draw.pop_clip();
    top += box.m_h + pad;
  }
  if (m_messages.empty())
    return draw.pop_clip();
  auto y = bounds.m_y + bounds.m_h;
  auto height = draw.line_height(font) + pad * 2.f;
  for (auto it = m_messages.rbegin(); it != m_messages.rend(); ++it)
  {
    y -= height + pad;
    if (y < top)
      break;
    auto w = (std::min)(width, draw.measure_text(it->text.c_str(), font) + pad * 3.f);
    auto alpha = (std::min)(1.f, it->remaining * 4.f);
    ui_dimension box(right - w, y, w, height);
    draw.draw_rectangle(box, faded(style.m_background, 0.9f * alpha));
    draw.draw_rectangle({box.m_x, y, 3.f, height}, faded(style.m_accent, alpha));
    draw.push_clip(box);
    draw.draw_text(it->text.c_str(), box.m_x + pad * 2.f, y, faded(style.m_text, alpha), font, height);
    draw.pop_clip();
  }
  draw.pop_clip();
}

ui_workspace::~ui_workspace()
{
  for (auto& item : m_panels)
  {
    set_edge(item, ui_dock::floating);
    item.form->set_draw_cursor(true);
  }
}

ui_workspace::panel* ui_workspace::find(const std::string& id) const
{
  for (auto item : m_stack)
    if (item->id == id)
      return item;
  return nullptr;
}

bool ui_workspace::add(const std::string& id, std::shared_ptr<ui_form> form)
{
  if (!valid_id(id) || !form)
    return false;
  for (const auto& item : m_panels)
    if (item.id == id || item.form == form)
      return false;
  auto where = m_panels.begin();
  while (where != m_panels.end() && where->id < id)
    ++where;
  auto item = m_panels.insert(where, {id, form, form->get_dimensions(), ui_dock::floating});
  form->set_draw_cursor(false);
  form->set_docked(false);
  if (interactive(*form))
    activate(nullptr);
  m_stack.push_back(&*item);
  return true;
}

bool ui_workspace::remove(const std::string& id)
{
  for (auto it = m_panels.begin(); it != m_panels.end(); ++it)
  {
    if (it->id != id)
      continue;
    if (m_capture == &*it)
      release();
    if (m_hover == &*it)
      m_hover = nullptr;
    auto form = it->form;
    set_edge(*it, ui_dock::floating);
    m_stack.erase(std::find(m_stack.begin(), m_stack.end(), &*it));
    m_panels.erase(it);
    form->set_draw_cursor(true);
    form->cancel_input();
    return true;
  }
  return false;
}

ui_workspace::panel* ui_workspace::hit() const
{
  if (!m_has_pointer || !contains(m_bounds, m_mouse))
    return nullptr;
  for (auto it = m_stack.rbegin(); it != m_stack.rend(); ++it)
  {
    auto& form = *(*it)->form;
    if (interactive(form) && (contains(form.get_dimensions(), m_mouse) || form.popup_hit(m_mouse)))
      return *it;
  }
  return nullptr;
}

ui_workspace::panel* ui_workspace::keyboard_target(bool tab) const
{
  panel* front = nullptr;
  for (auto it = m_stack.rbegin(); it != m_stack.rend(); ++it)
  {
    if (!interactive(*(*it)->form))
      continue;
    if ((*it)->form->wants_keyboard())
      return *it;
    if (!front)
      front = *it;
  }
  return tab ? front : nullptr;
}

bool ui_workspace::wants_mouse() const
{
  return m_capture ? interactive(*m_capture->form) : !pressed(m_mouse) && hit();
}

bool ui_workspace::wants_keyboard() const
{
  return keyboard_target(false) != nullptr;
}

void ui_workspace::activate(panel* target)
{
  auto previous = keyboard_target(true);
  if (target && m_stack.back() != target)
  {
    auto it = std::find(m_stack.begin(), m_stack.end(), target);
    std::rotate(it, it + 1, m_stack.end());
  }
  if (previous && previous != target)
  {
    auto form = previous->form;
    form->clear_focus();
  }
}

bool ui_workspace::raise(const std::string& id)
{
  auto target = find(id);
  if (!target)
    return false;
  activate(target);
  return true;
}

void ui_workspace::leave()
{
  if (m_hover)
  {
    auto old = m_hover->form;
    m_hover = nullptr;
    old->pointer_leave();
  }
}

void ui_workspace::release()
{
  m_capture = nullptr;
  m_drag = drag::none;
  m_preview = ui_dock::floating;
}

void ui_workspace::set_edge(panel& item, ui_dock edge)
{
  if (item.edge == edge)
    return;
  if (item.edge == ui_dock::floating)
    item.floating = item.form->get_dimensions();
  item.edge = edge;
  item.form->set_docked(edge != ui_dock::floating);
  if (edge == ui_dock::floating)
    item.form->set_dimensions(item.floating);
}

bool ui_workspace::dock(const std::string& id, ui_dock edge, float fraction)
{
  auto item = find(id);
  if (!item || edge < ui_dock::left || edge > ui_dock::floating || !valid_fraction(fraction))
    return false;
  if (m_capture == item)
  {
    release();
    item->form->cancel_input();
  }
  if (edge != ui_dock::floating)
    m_split[side(edge)] = fraction;
  set_edge(*item, edge);
  layout_docks();
  return true;
}

ui_dock ui_workspace::docked(const std::string& id) const
{
  auto item = find(id);
  return item ? item->edge : ui_dock::floating;
}

ui_dimension ui_workspace::layout_docks(ui_dock preview)
{
  if (m_bounds.m_w <= 0.f || m_bounds.m_h <= 0.f)
    return {};
  auto edge_of = [&](const panel& item)
  {
    return preview != ui_dock::floating && &item == m_capture ? preview : item.edge;
  };
  int count[4] = {};
  for (const auto& item : m_panels)
    if (edge_of(item) != ui_dock::floating && item.form->get_visible())
      ++count[side(edge_of(item))];
  if (!count[0] && !count[1] && !count[2] && !count[3])
    return {};

  // Top and bottom span the viewport; side lanes share the remaining height.
  float span[4];
  for (int i = 0; i < 4; i += 2)
  {
    auto extent = i == 0 ? m_bounds.m_w : m_bounds.m_h;
    auto limit = i == 2 && (count[0] || count[1]) ? 0.8f : 1.f;
    auto a = count[i] ? m_split[i] : 0.f;
    auto b = count[i + 1] ? m_split[i + 1] : 0.f;
    if (a + b > limit)
      extent *= limit / (a + b);
    span[i] = extent * a;
    span[i + 1] = extent * b;
  }
  auto mid = m_bounds.m_y + span[2];
  auto h = m_bounds.m_h - span[2] - span[3];
  ui_dimension lanes[] = {
    {m_bounds.m_x, mid, span[0], h},
    {m_bounds.m_x + m_bounds.m_w - span[1], mid, span[1], h},
    {m_bounds.m_x, m_bounds.m_y, m_bounds.m_w, span[2]},
    {m_bounds.m_x, m_bounds.m_y + m_bounds.m_h - span[3], m_bounds.m_w, span[3]}
  };
  int index[4] = {};
  for (auto& item : m_panels)
  {
    auto edge = edge_of(item);
    if (edge == ui_dock::floating || !item.form->get_visible())
      continue;
    auto i = side(edge);
    auto rect = lanes[i];
    if (i < 2)
    {
      rect.m_h /= count[i];
      rect.m_y += rect.m_h * index[i]++;
    }
    else
    {
      rect.m_w /= count[i];
      rect.m_x += rect.m_w * index[i]++;
    }
    if (preview == ui_dock::floating)
      item.form->set_dimensions(rect);
    else if (&item == m_capture)
      return rect;
  }
  return {};
}

void ui_workspace::begin_drag(panel& item)
{
  if (!m_mouse.buttons[ui_button_left] || item.form->popup_hit(m_mouse) || item.form->close_hit(m_mouse))
    return;
  m_origin = item.form->get_dimensions();
  m_press_x = m_mouse.pos_x;
  m_press_y = m_mouse.pos_y;
  if (m_style->m_window_resize_enabled && contains(splitter(m_origin, item.edge, 4.f), m_mouse))
  {
    m_drag = drag::resize;
    m_other_split = m_split[side(item.edge) ^ 1];
  }
  else if (m_press_y < m_origin.m_y + item.form->title_height())
    m_drag = drag::title;
  else
    return;
  item.form->clear_focus();
  leave();
}

void ui_workspace::update_drag()
{
  auto& item = *m_capture;
  auto dx = m_mouse.pos_x - m_press_x;
  auto dy = m_mouse.pos_y - m_press_y;
  if (m_drag == drag::resize)
  {
    auto i = side(item.edge);
    auto opposite = i ^ 1;
    auto extent = i < 2 ? m_bounds.m_w : m_bounds.m_h;
    if (extent <= 0.f)
      return;
    bool paired = false, has_sides = false;
    for (const auto& other : m_panels)
    {
      if (!other.form->get_visible())
        continue;
      paired |= side(other.edge) == opposite;
      has_sides |= side(other.edge) < 2;
    }
    auto limit = i >= 2 && has_sides ? 0.8f : 1.f;
    auto change = i < 2 ? dx : dy;
    auto start = i < 2 ? m_origin.m_w : m_origin.m_h;
    auto fraction = (start + (i % 2 ? -change : change)) / extent;
    m_split[i] = clamp(fraction, 0.1f, (std::min)(0.9f, limit - (paired ? 0.1f : 0.f)));
    if (paired)
    {
      auto remaining = (std::max)(0.1f, limit - m_split[i]);
      auto adjacent = start / extent + m_other_split >= limit - 0.00001f;
      m_split[opposite] = adjacent ? remaining : (std::min)(m_other_split, remaining);
    }
    layout_docks();
    return;
  }
  if (m_drag == drag::title)
  {
    if (dx * dx + dy * dy < 9.f)
      return;
    if (item.edge != ui_dock::floating)
    {
      auto anchor = (m_press_x - m_origin.m_x) / m_origin.m_w;
      set_edge(item, ui_dock::floating);
      m_origin.m_w = item.floating.m_w;
      m_origin.m_h = item.floating.m_h;
      m_origin.m_x = m_press_x - anchor * m_origin.m_w;
    }
    m_drag = drag::move;
  }
  auto position = m_origin;
  position.m_x += dx;
  position.m_y += dy;
  item.form->set_dimensions(position);
  m_preview = nearest_edge(m_bounds, m_mouse);
  if (!m_mouse.buttons[ui_button_left] && m_preview != ui_dock::floating)
  {
    set_edge(item, m_preview);
    layout_docks();
  }
}

void ui_workspace::input(ui_input& event)
{
  if (event.focus_lost)
  {
    m_mouse = {};
    m_has_pointer = false;
    m_hover = nullptr;
    release();
    for (auto& item : m_panels)
      item.form->cancel_input();
    return;
  }
  if (event.keyboard())
  {
    if (!event.handled)
      if (auto target = keyboard_target(event.key == ui_key_tab))
      {
        auto form = target->form;
        form->input(event);
      }
    return;
  }

  auto was_down = pressed(m_mouse);
  m_mouse = event.mouse;
  m_has_pointer = true;
  auto down = pressed(m_mouse);
  if (m_capture && !interactive(*m_capture->form))
    release();
  if (event.handled)
  {
    if (m_capture && !down)
    {
      auto form = m_capture->form;
      release();
      form->cancel_input();
    }
    return;
  }
  // A drag that started in the game must remain there through button-up.
  if (!m_capture && was_down)
    return;
  auto target = m_capture ? m_capture : hit();
  if (m_hover && target != m_hover)
  {
    leave();
    target = m_capture ? m_capture : hit();
  }
  if (!was_down && down)
  {
    m_capture = target;
    activate(target);
    if (m_capture)
      begin_drag(*m_capture);
    target = m_capture;
  }
  if (!target)
    return;
  if (m_drag != drag::none)
  {
    if (was_down)
      update_drag();
    if (!m_mouse.buttons[ui_button_left])
      release();
  }
  else
  {
    m_hover = target;
    auto form = target->form;
    form->input(event);
  }
  if (down || was_down)
    event.handled = true;
  if (was_down && !down)
  {
    release();
    if (m_hover && hit() != m_hover)
      leave();
  }
}

void ui_workspace::think(std::shared_ptr<ui_style> style, ui_dimension bounds)
{
  m_style = std::move(style);
  m_bounds = bounds;
  if (m_capture && !interactive(*m_capture->form))
    release();
  if (m_hover && !interactive(*m_hover->form))
    leave();
  if (bounds.m_w <= 0.f || bounds.m_h <= 0.f)
    return;
  layout_docks();
  for (auto& item : m_panels)
  {
    auto& form = *item.form;
    if (!form.get_visible())
      continue;
    if (item.edge == ui_dock::floating)
    {
      auto r = form.get_dimensions();
      auto visible = (std::min)(48.f, (std::min)(r.m_w, bounds.m_w));
      auto title = (std::min)(bounds.m_h, (std::max)(form.title_height(), m_style->m_window_title_height));
      r.m_x = clamp(r.m_x, bounds.m_x + visible - r.m_w, bounds.m_x + bounds.m_w - visible);
      r.m_y = clamp(r.m_y, bounds.m_y, bounds.m_y + bounds.m_h - title);
      form.set_dimensions(r);
    }
    form.think(m_style);
  }
  if (m_hover && !m_capture && m_hover != hit())
    leave();
}

void ui_workspace::render(std::shared_ptr<ui_draw> draw)
{
  if (!m_style || m_bounds.m_w <= 0.f || m_bounds.m_h <= 0.f)
    return;
  draw->push_clip(m_bounds);
  for (auto item : m_stack)
  {
    if (!item->form->get_visible())
      continue;
    item->form->render(draw);
    if (item->edge != ui_dock::floating && m_style->m_window_resize_enabled)
    {
      auto box = item->form->get_dimensions();
      auto hot = (m_hover == item && contains(splitter(box, item->edge, 4.f), m_mouse)) ||
        (m_capture == item && m_drag == drag::resize);
      draw->draw_rectangle(splitter(box, item->edge, hot ? 3.f : 1.f), hot ? m_style->m_accent : m_style->m_border);
    }
  }
  if (m_preview != ui_dock::floating)
  {
    auto r = layout_docks(m_preview);
    draw->draw_rectangle(r, faded(m_style->m_accent, 0.24f));
    for (int i = 0; i < 4; ++i)
      draw->draw_rectangle(splitter(r, static_cast<ui_dock>(i), 2.f), m_style->m_accent);
  }
  draw->pop_clip();
  hud.render(*draw, *m_style, m_bounds);
}

namespace
{
  using sections = std::map<std::string, ui_section*>;

  bool collect_sections(const ui_parent& root, sections& out)
  {
    for (const auto& child : root.get_children())
    {
      if (auto section = dynamic_cast<ui_section*>(child.get()))
        if (!valid_id(section->id()) || !out.emplace(section->id(), section).second)
          return false;
      if (auto parent = dynamic_cast<ui_parent*>(child.get()))
        if (!collect_sections(*parent, out))
          return false;
      if (auto canvas = dynamic_cast<ui_canvas*>(child.get()))
        for (const auto& node : canvas->get_nodes())
          if (!collect_sections(*node, out))
            return false;
    }
    return true;
  }

  bool valid_rect(ui_dimension r)
  {
    return std::abs(r.m_x) <= 1048576.f && std::abs(r.m_y) <= 1048576.f &&
      r.m_w >= 1.f && r.m_w <= 65536.f && r.m_h >= 1.f && r.m_h <= 65536.f;
  }

  bool read_line(std::istream& input, std::string& line)
  {
    char buffer[1040];
    if (!input.getline(buffer, sizeof(buffer)) || input.eof())
      return false;
    line.assign(buffer, static_cast<std::size_t>(input.gcount() - 1));
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    return true;
  }
}

bool ui_workspace::save(std::ostream& output) const
{
  std::stringstream data;
  data.imbue(std::locale::classic());
  data.precision(std::numeric_limits<float>::max_digits10);
  data << "bad-ui workspace 1\n" << m_split[0] << ' ' << m_split[1] << ' ' << m_split[2] << ' ' << m_split[3] << '\n';
  for (auto item : m_stack)
  {
    auto rect = item->edge == ui_dock::floating ? item->form->get_dimensions() : item->floating;
    sections children;
    if (!valid_rect(rect) || !collect_sections(*item->form, children))
      return false;
    data << "form " << item->id << '\n' << side(item->edge) << ' ' << item->form->get_visible() << ' '
      << rect.m_x << ' ' << rect.m_y << ' ' << rect.m_w << ' ' << rect.m_h << '\n';
    for (const auto& section : children)
      data << (section.second->get_expanded() ? "+ " : "- ") << section.first << '\n';
  }
  data << "end\n";
  return data && (output << data.rdbuf());
}

bool ui_workspace::load(std::istream& input)
{
  std::string line;
  if (!read_line(input, line) || line != "bad-ui workspace 1" || !read_line(input, line))
    return false;
  std::istringstream numbers(line);
  numbers.imbue(std::locale::classic());
  std::array<float, 4> split;
  for (auto& value : split)
    if (!(numbers >> value) || !valid_fraction(value))
      return false;
  if (!numbers.eof())
    return false;

  struct state
  {
    ui_dimension rect;
    int edge, visible;
  };
  std::vector<state> states(m_stack.size());
  std::vector<panel*> stack;
  std::vector<std::pair<ui_section*, bool>> expanded;
  stack.reserve(states.size());
  for (auto& window : states)
  {
    if (!read_line(input, line) || line.compare(0, 5, "form ") != 0)
      return false;
    auto item = find(line.substr(5));
    if (!item || std::find(stack.begin(), stack.end(), item) != stack.end())
      return false;
    stack.push_back(item);
    if (!read_line(input, line))
      return false;
    numbers.clear();
    numbers.str(line);
    auto& r = window.rect;
    if (!(numbers >> window.edge >> window.visible >> r.m_x >> r.m_y >> r.m_w >> r.m_h) || !numbers.eof() ||
        window.edge < 0 || window.edge > side(ui_dock::floating) ||
        (window.visible != 0 && window.visible != 1) || !valid_rect(r))
      return false;

    sections children;
    if (!collect_sections(*item->form, children))
      return false;
    while (!children.empty())
    {
      if (!read_line(input, line) || line.size() < 3 || (line[0] != '+' && line[0] != '-') || line[1] != ' ')
        return false;
      auto section = children.find(line.substr(2));
      if (section == children.end())
        return false;
      expanded.emplace_back(section->second, line[0] == '+');
      children.erase(section);
    }
  }
  if (!read_line(input, line) || line != "end" || input.peek() != std::char_traits<char>::eof() || input.bad())
    return false;

  release();
  m_hover = nullptr;
  m_stack.swap(stack);
  m_split = split;
  for (std::size_t i = 0; i < m_stack.size(); ++i)
  {
    auto& item = *m_stack[i];
    item.form->cancel_input();
    item.floating = states[i].rect;
    item.edge = static_cast<ui_dock>(states[i].edge);
    item.form->set_docked(item.edge != ui_dock::floating);
    item.form->set_dimensions(item.floating);
    item.form->set_visible(states[i].visible != 0);
  }
  for (const auto& entry : expanded)
    entry.first->set_expanded(entry.second);
  layout_docks();
  return true;
}
