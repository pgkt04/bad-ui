#pragma once

#include "ui_parent.h"
#include <deque>
#include <map>

class ui_text_input;
class ui_row_range;

enum class ui_log_level { info, warning, error };

struct ui_log_line
{
  std::string text;
  ui_log_level level;
};

class ui_log_view : public ui_parent
{
public:
  explicit ui_log_view(float height = 200.f, std::size_t capacity = 1024);
  ui_log_view(const ui_log_view&) = delete;
  ui_log_view& operator=(const ui_log_view&) = delete;

  void log(std::string text, ui_log_level level = ui_log_level::info);
  void clear_log();
  std::size_t log_size() const { return m_log.size(); }
  std::size_t filtered_count() const { return m_matches.size(); }
  const ui_log_line& filtered_line(std::size_t row) const { return *m_matches.at(row); }
  void set_search(const std::string& text);
  const std::string& search() const { return m_search; }
  void set_level_enabled(ui_log_level level, bool enabled);
  bool level_enabled(ui_log_level level) const { return m_enabled[static_cast<int>(level)]; }
  void set_follow_tail(bool follow);
  bool following_tail() const { return m_follow; }

  float get_min_width(std::shared_ptr<ui_style> style) override;
  float get_row_height(const ui_style& style) const override;
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& event) override;
  void cancel_input() override;
  void render(std::shared_ptr<ui_draw> draw) override;

protected:
  std::shared_ptr<ui_text_input> m_prompt;

private:
  float m_height;
  std::size_t m_capacity;
  std::deque<ui_log_line> m_log;
  // deque keeps references stable across appends; expire the front before eviction.
  std::deque<const ui_log_line*> m_matches;
  bool m_enabled[3] = { true, true, true };
  std::string m_search;
  std::shared_ptr<ui_text_input> m_find;
  ui_dimension m_buttons[5], m_body;
  float m_row = 0.f, m_label_width = 0.f, m_scroll = 0.f;
  bool m_follow = true, m_dragging = false;
  float m_grab = 0.f;

  void append(std::string text, ui_log_level level);
  bool matches(const ui_log_line& line) const;
  void refilter();
  ui_row_range rows() const;
  ui_dimension thumb(const ui_row_range& range) const;
};

class ui_console : public ui_log_view
{
public:
  using command = std::function<void(const std::string& args)>;

  explicit ui_console(float height = 300.f, std::size_t capacity = 1024);
  bool register_command(std::string name, command handler);
  bool execute(std::string line);
  void focus_prompt();
  const std::string& command_line() const { return m_line; }

private:
  class prompt_input;
  std::map<std::string, command> m_commands;
  std::deque<std::string> m_history;
  std::size_t m_cursor = 0;
  std::string m_line, m_draft, m_prefix;

  void reset_navigation();
  void recall(bool older);
  void complete();
};
