#pragma once

#include "ui_control.h"

class ui_edit_line
{
  std::size_t m_cursor = 0;
  std::size_t m_anchor = 0;
  float m_scroll = 0.f;
  std::string m_prefix;

  void constrain(const std::string& text);
  float width(const std::string& text, std::size_t end, const ui_style& style, ui_font font);

public:
  void reset(const std::string& text, bool select_all = false);
  // Returns whether the string changed. Navigation only sets event.handled.
  bool input(ui_input& event, std::string& text);
  void place(const std::string& text, float x, ui_dimension area, const ui_style& style, ui_font font, bool extend);
  void render(ui_draw& draw, const std::string& text, ui_dimension area, const ui_style& style, ui_font font, bool focused);
};

class ui_text_input : public ui_field
{
  std::string* m_value;
  std::string m_original, m_placeholder;
  ui_edit_line m_line;
  bool m_editing = false;

  void begin_edit();
  void focus_changed(bool focused) override;

public:
  ui_text_input(const char* name, std::string* value);
  void set_placeholder(const char* text) { m_placeholder = text ? text : ""; }
  // Replaces the binding and the Escape baseline without firing callbacks.
  void set_text(const std::string& value);
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& event) override;
  void cancel_input() override;
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};

class ui_number_field : public ui_field
{
  enum class mode { idle, pressed, dragging, editing };
  mode m_mode = mode::idle;
  int* m_integer;
  float* m_values;
  int m_count;
  int m_index = 0;
  float m_speed;
  float m_start_x = 0.f;
  double m_start_value = 0.;
  std::string m_text;
  ui_edit_line m_line;
  bool m_dirty = false;
  bool m_invalid = false;

  double value(int index) const;
  void assign(double next);
  void begin_edit();
  void finish_edit(bool enter);
  void keyboard(ui_input& event);
  void focus_changed(bool focused) override;
  float axis_space(const ui_style& style) const;
  ui_dimension component(ui_dimension area, int index, const ui_style& style) const;
  ui_dimension text_area(ui_dimension area, const ui_style& style) const;

protected:
  ui_number_field(const char* name, float* values, int* integer, int count, float speed);

public:
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& event) override;
  void cancel_input() override;
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};

class ui_input_float : public ui_number_field
{
public:
  ui_input_float(const char* name, float* value) : ui_number_field(name, value, nullptr, 1, 0.f) {}
};

class ui_input_int : public ui_number_field
{
public:
  ui_input_int(const char* name, int* value) : ui_number_field(name, nullptr, value, 1, 0.f) {}
};

class ui_drag_float : public ui_number_field
{
public:
  ui_drag_float(const char* name, float* value, float speed = 0.1f) : ui_number_field(name, value, nullptr, 1, speed) {}
};

class ui_drag_int : public ui_number_field
{
public:
  ui_drag_int(const char* name, int* value, float speed = 1.f) : ui_number_field(name, nullptr, value, 1, speed) {}
};

class ui_vec2 : public ui_number_field
{
public:
  ui_vec2(const char* name, float* values, float speed = 0.1f) : ui_number_field(name, values, nullptr, 2, speed) {}
};

class ui_vec3 : public ui_number_field
{
public:
  ui_vec3(const char* name, float* values, float speed = 0.1f) : ui_number_field(name, values, nullptr, 3, speed) {}
};

class ui_vec4 : public ui_number_field
{
public:
  ui_vec4(const char* name, float* values, float speed = 0.1f) : ui_number_field(name, values, nullptr, 4, speed) {}
};
