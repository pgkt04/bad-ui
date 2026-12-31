#include "ui_console.h"
#include "ui_edit.h"
#include "ui_table.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace
{
  const char* const buttons[] = { "Info", "Warn", "Error", "Tail", "Clear" };
  const char* const separators = " \t\r\n";

  ui_color level_color(int level, const ui_style& style)
  {
    if (level == 1) return { 239, 180, 82, 255 };
    if (level == 2) return { 248, 104, 96, 255 };
    return style.text_tint(0.74f);
  }

  char fold(char c)
  {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c;
  }

  bool starts_with(const std::string& text, const std::string& prefix)
  {
    return text.compare(0, prefix.size(), prefix) == 0;
  }
}

ui_log_view::ui_log_view(float height, std::size_t capacity)
  : m_height(height), m_capacity(capacity > INT_MAX ? INT_MAX : capacity),
    m_find(std::make_shared<ui_text_input>("", &m_search))
{
  m_find->set_placeholder("Search log");
  m_find->on_change([this] { refilter(); });
  push(m_find);
}

bool ui_log_view::matches(const ui_log_line& line) const
{
  if (!level_enabled(line.level))
    return false;
  if (m_search.empty())
    return true;
  return std::search(line.text.begin(), line.text.end(), m_search.begin(), m_search.end(),
    [](char a, char b) { return fold(a) == fold(b); }) != line.text.end();
}

void ui_log_view::append(std::string text, ui_log_level level)
{
  if (m_log.size() == m_capacity)
  {
    if (!m_matches.empty() && m_matches.front() == &m_log.front())
    {
      m_matches.pop_front();
      if (!m_follow)
        m_scroll = std::fmax(0.f, m_scroll - m_row);
    }
    m_log.pop_front();
  }
  m_log.push_back({ std::move(text), level });
  if (matches(m_log.back()))
    m_matches.push_back(&m_log.back());
}

void ui_log_view::log(std::string text, ui_log_level level)
{
  if (!m_capacity)
    return;
  auto end = text.find_first_of("\r\n");
  if (end == std::string::npos)
  {
    append(std::move(text), level);
    return;
  }
  std::size_t start = 0;
  while (end != std::string::npos)
  {
    append(text.substr(start, end - start), level);
    start = end + 1;
    if (text[end] == '\r' && start < text.size() && text[start] == '\n')
      ++start;
    end = text.find_first_of("\r\n", start);
  }
  if (start < text.size())
    append(text.substr(start), level);
}

void ui_log_view::clear_log()
{
  m_matches.clear();
  m_log.clear();
  m_scroll = 0.f;
  m_dragging = false;
}

void ui_log_view::refilter()
{
  m_matches.clear();
  for (const auto& line : m_log)
    if (matches(line))
      m_matches.push_back(&line);
  m_scroll = 0.f;
  m_dragging = false;
}

void ui_log_view::set_search(const std::string& text)
{
  m_find->set_text(text);
  refilter();
}

void ui_log_view::set_level_enabled(ui_log_level level, bool enabled)
{
  if (level_enabled(level) == enabled)
    return;
  m_enabled[static_cast<int>(level)] = enabled;
  refilter();
}

void ui_log_view::set_follow_tail(bool follow)
{
  if (m_follow && !follow)
    m_scroll = rows().scroll;
  m_follow = follow;
}

float ui_log_view::get_min_width(std::shared_ptr<ui_style> style)
{
  auto font = get_font(*style);
  auto width = style->measure_text("Search log", font) + 3.f * style->m_padding;
  for (auto label : buttons)
    width += style->measure_text(label, font) + 3.f * style->m_padding;
  return width;
}

float ui_log_view::get_row_height(const ui_style& style) const
{
  auto row = ui_object::get_row_height(style);
  auto minimum = std::fmax(m_find->get_row_height(style), row) + row + style.m_padding;
  if (m_prompt)
    minimum += m_prompt->get_row_height(style) + style.m_padding;
  return std::fmax(m_height, minimum);
}

bool ui_log_view::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  if (!begin_layout(*style))
  {
    think_children(style);
    return true;
  }
  auto area = get_dimensions();
  auto pad = style->m_padding;
  auto font = get_font(*style);
  m_row = ui_object::get_row_height(*style);
  auto height = std::fmax(m_find->get_row_height(*style), m_row);
  auto right = area.m_x + area.m_w - pad;
  m_label_width = 0.f;
  for (int i = 4; i >= 0; --i)
  {
    auto width = style->measure_text(buttons[i], font) + 2.f * pad;
    if (i < 3)
      m_label_width = std::fmax(m_label_width, width);
    right -= width;
    m_buttons[i] = { right, area.m_y, width, height };
    right -= pad;
  }
  auto search_width = right - area.m_x + pad;
  auto top = area.m_y + height + pad;
  if (search_width < m_find->get_min_width(style))
  {
    search_width = area.m_w;
    for (auto& button : m_buttons)
      button.m_y = top;
    top += height + pad;
  }
  m_find->set_dimensions({ area.m_x, area.m_y, std::fmax(0.f, search_width), height });
  auto bottom = area.m_y + area.m_h;
  if (m_prompt)
  {
    auto prompt_height = m_prompt->get_row_height(*style);
    auto indent = style->measure_text(">", font) + pad;
    bottom -= prompt_height;
    m_prompt->set_dimensions({ area.m_x + indent, bottom, std::fmax(0.f, area.m_w - indent), prompt_height });
    bottom -= pad;
  }
  m_body = { area.m_x, top, std::fmax(0.f, area.m_w - pad), std::fmax(0.f, bottom - top) };
  for (const auto& child : get_children())
    child->set_parent_dimensions(area);
  think_children(style);
  return true;
}

ui_row_range ui_log_view::rows() const
{
  auto count = static_cast<int>(m_matches.size());
  return { count, m_row, m_body.m_h, m_follow ? count * m_row : m_scroll };
}

ui_dimension ui_log_view::thumb(const ui_row_range& range) const
{
  auto h = std::fmin(m_body.m_h, std::fmax(m_row, m_body.m_h * m_body.m_h / (m_body.m_h + range.max_scroll)));
  auto top = (m_body.m_h - h) * range.scroll / range.max_scroll;
  return { m_body.m_x + m_body.m_w - 6.f, m_body.m_y + top, 6.f, h };
}

void ui_log_view::cancel_input()
{
  m_dragging = false;
  ui_parent::cancel_input();
}

void ui_log_view::input(ui_input& event)
{
  auto fresh = take_fresh_press(event);
  if (!event.mouse.buttons[ui_button_left])
    m_dragging = false;
  if (!get_style() || event.handled)
    return;
  input_children(event, false);
  if (event.handled)
    return;
  auto& mouse = event.mouse;
  auto bounds = get_dimensions();
  if (fresh && UI_IN_AREA(mouse, bounds))
  {
    for (int i = 0; i < 5; ++i)
    {
      if (!(UI_IN_AREA(mouse, m_buttons[i])))
        continue;
      if (i < 3)
        set_level_enabled(static_cast<ui_log_level>(i), !m_enabled[i]);
      else if (i == 3)
        set_follow_tail(!m_follow);
      else
        clear_log();
      event.handled = true;
      return;
    }
  }
  auto range = rows();
  if (range.max_scroll <= 0.f)
    return;
  auto over = UI_IN_AREA(mouse, m_body);
  auto bar = thumb(range);
  if (fresh && over && mouse.pos_x >= bar.m_x - 2.f)
  {
    m_dragging = true;
    m_grab = (UI_IN_AREA(mouse, bar)) ? mouse.pos_y - bar.m_y : bar.m_h * 0.5f;
  }
  auto next = range.scroll;
  if (m_dragging && m_body.m_h > bar.m_h)
    next = (mouse.pos_y - m_body.m_y - m_grab) * range.max_scroll / (m_body.m_h - bar.m_h);
  else if (over && mouse.wheel_delta != 0.f)
    next -= mouse.wheel_delta;
  next = std::fmax(0.f, std::fmin(next, range.max_scroll));
  if (next != range.scroll || m_dragging)
  {
    m_scroll = next;
    m_follow = next == range.max_scroll;
    event.handled = true;
  }
}

void ui_log_view::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style)
    return;
  auto font = get_font(*style);
  auto pad = style->m_padding;
  draw->push_clip(get_dimensions());
  for (int i = 0; i < 5; ++i)
  {
    auto button = m_buttons[i];
    auto active = i < 3 ? m_enabled[i] : i == 3 && m_follow;
    auto color = i < 3 ? level_color(i, *style) : style->m_accent;
    draw->draw_rectangle(button, style->m_foreground);
    draw->draw_text(buttons[i], button.m_x + pad, button.m_y,
      active || i == 4 ? style->m_text : style->text_tint(0.46f), font, button.m_h);
    if (active)
      draw->draw_rectangle({ button.m_x, button.m_y + button.m_h - 2.f, button.m_w, 2.f }, color);
  }
  auto range = rows();
  auto area = m_body;
  draw->draw_rectangle(area, style->m_background);
  if (range.max_scroll > 0.f)
  {
    auto bar = thumb(range);
    draw->draw_rectangle({ bar.m_x, area.m_y, bar.m_w, area.m_h }, style->m_foreground);
    draw->draw_rectangle(bar, style->m_accent);
    area.m_w -= bar.m_w + 2.f;
  }
  draw->push_clip(area);
  ui_dimension clip;
  draw->get_clip(clip);
  if (m_matches.empty())
    draw->draw_text(m_log.empty() ? "No messages" : "No matches", area.m_x + pad, area.m_y,
      style->text_tint(0.65f), font, m_row);
  for (int i = range.first; i < range.last; ++i)
  {
    auto y = area.m_y + i * m_row - range.scroll;
    if (y >= clip.m_y + clip.m_h)
      break;
    if (y + m_row <= clip.m_y)
      continue;
    const auto& line = *m_matches[i];
    auto level = static_cast<int>(line.level);
    if (i % 2)
      draw->draw_rectangle({ area.m_x, y, area.m_w, m_row }, style->m_foreground);
    draw->draw_text(buttons[level], area.m_x + pad, y, level_color(level, *style), font, m_row);
    draw->draw_text(line.text.c_str(), area.m_x + m_label_width, y, style->m_text, font, m_row);
  }
  draw->pop_clip();
  if (m_prompt)
  {
    auto field = m_prompt->get_dimensions();
    draw->draw_text(">", m_body.m_x, field.m_y, style->m_accent, font, field.m_h);
  }
  render_children(draw, false);
  draw->pop_clip();
}

class ui_console::prompt_input : public ui_text_input
{
  ui_console& m_console;

public:
  explicit prompt_input(ui_console& owner) : ui_text_input("", &owner.m_line), m_console(owner) {}

  bool accepts_tab() const override
  {
    const auto& line = m_console.m_line;
    if (line.empty() || line.find_first_of(separators) != std::string::npos)
      return false;
    auto match = m_console.m_commands.lower_bound(line);
    return match != m_console.m_commands.end() && starts_with(match->first, line);
  }

  void input(ui_input& event) override
  {
    if (!event.handled && get_focused())
    {
      if (event.key == ui_key_up || event.key == ui_key_down)
      {
        m_console.recall(event.key == ui_key_up);
        event.handled = true;
        return;
      }
      if (event.key == ui_key_tab && accepts_tab())
      {
        m_console.complete();
        event.handled = true;
        return;
      }
      if (event.key == ui_key_escape && !m_console.m_line.empty())
      {
        set_text("");
        m_console.reset_navigation();
        event.handled = true;
        return;
      }
    }
    ui_text_input::input(event);
  }
};

ui_console::ui_console(float height, std::size_t capacity) : ui_log_view(height, capacity)
{
  m_prompt = std::make_shared<prompt_input>(*this);
  m_prompt->set_placeholder("Command   /   Tab to complete, Up for history");
  m_prompt->on_change([this] { reset_navigation(); });
  m_prompt->on_enter([this]
  {
    execute(m_line);
    m_prompt->set_text("");
    reset_navigation();
    notify_enter();
  });
  push(m_prompt);
}

void ui_console::focus_prompt()
{
  m_prompt->focus();
}

bool ui_console::register_command(std::string name, command handler)
{
  if (name.empty() || !handler)
    return false;
  for (unsigned char c : name)
    if (c <= ' ' || c == 127)
      return false;
  return m_commands.emplace(std::move(name), std::move(handler)).second;
}

bool ui_console::execute(std::string line)
{
  auto start = line.find_first_not_of(separators);
  if (start == std::string::npos || line.find_first_of("\r\n") != std::string::npos)
    return false;
  if (start)
    line.erase(0, start);
  auto split = line.find_first_of(separators);
  auto name = line.substr(0, split);
  auto args = line.find_first_not_of(separators, split);
  auto found = m_commands.find(name);
  std::string argument;
  if (found != m_commands.end() && args != std::string::npos)
    argument = line.substr(args);
  std::replace(line.begin(), line.end(), '\t', ' ');
  log("> " + line);
  if (m_history.empty() || m_history.back() != line)
  {
    if (m_history.size() == 128)
      m_history.pop_front();
    m_history.push_back(std::move(line));
  }
  reset_navigation();
  if (found == m_commands.end())
  {
    log("Unknown command: " + name, ui_log_level::error);
    return false;
  }
  found->second(argument);
  return true;
}

void ui_console::reset_navigation()
{
  m_cursor = m_history.size();
  m_draft.clear();
  m_prefix.clear();
}

void ui_console::recall(bool older)
{
  if (older)
  {
    if (!m_cursor)
      return;
    if (m_cursor == m_history.size())
      m_draft = m_line;
    --m_cursor;
  }
  else
  {
    if (m_cursor == m_history.size())
      return;
    ++m_cursor;
  }
  m_prefix.clear();
  m_prompt->set_text(m_cursor == m_history.size() ? m_draft : m_history[m_cursor]);
}

void ui_console::complete()
{
  if (!m_prefix.empty())
  {
    auto next = m_commands.upper_bound(m_line);
    if (next == m_commands.end() || !starts_with(next->first, m_prefix))
      next = m_commands.lower_bound(m_prefix);
    m_prompt->set_text(next->first);
    return;
  }
  reset_navigation();
  auto it = m_commands.lower_bound(m_line);
  auto common = it->first;
  ++it;
  if (it == m_commands.end() || !starts_with(it->first, m_line))
  {
    m_prompt->set_text(common + " ");
    return;
  }
  m_prefix = m_line;
  std::string hints = common;
  for (; it != m_commands.end() && starts_with(it->first, m_prefix); ++it)
  {
    hints += "  ";
    hints += it->first;
    std::size_t length = m_prefix.size();
    while (length < common.size() && length < it->first.size() && common[length] == it->first[length])
      ++length;
    while (length && length < common.size() && (static_cast<unsigned char>(common[length]) & 0xc0) == 0x80)
      --length;
    common.resize(length);
  }
  log(std::move(hints));
  m_prompt->set_text(common);
}
