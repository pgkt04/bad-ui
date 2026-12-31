#pragma once

#include "ui_section.h"
#include "ui_checkbox.h"
#include "ui_edit.h"
#include "ui_slider.h"
#include "ui_table.h"
#include <array>

class ui_inspector : public ui_section
{
public:
  explicit ui_inspector(const char* title, bool expanded = true) : ui_section(title, expanded) {}

  ui_checkbox& add_property(const char* name, bool* value) { return checkbox(name, value); }
  ui_input_int& add_property(const char* name, int* value) { return input_int(name, value); }
  ui_input_float& add_property(const char* name, float* value) { return input_float(name, value); }
  ui_slider& add_property(const char* name, int* value, int low, int high) { return slider(name, value, low, high); }
  ui_slider& add_property(const char* name, float* value, float low, float high) { return slider(name, value, low, high); }
  ui_vec2& add_vec2(const char* name, float* values, float speed = 0.1f) { return vec2(name, values, speed); }
  ui_vec3& add_vec3(const char* name, float* values, float speed = 0.1f) { return vec3(name, values, speed); }
  ui_vec4& add_vec4(const char* name, float* values, float speed = 0.1f) { return vec4(name, values, speed); }
};

class ui_watch : public ui_row_view
{
public:
  explicit ui_watch(float height = 150.f);

  // Names are copied. Unpin hides a variable but keeps its binding for the All list;
  // remove it before the borrowed value goes out of scope.
  bool pin(const std::string& name, const bool* value);
  bool pin(const std::string& name, const int* value);
  bool pin(const std::string& name, const float* value);
  bool pin(const std::string& name, const double* value);
  bool pin(const std::string& name);
  bool unpin(const std::string& name);
  bool remove(const std::string& name);
  bool pinned(const std::string& name) const;
  std::string value(const std::string& name) const;

  int visible_count() const override { return static_cast<int>(m_visible.size()); }
  float get_min_width(std::shared_ptr<ui_style> style) override;
  void input(ui_input& event) override;

private:
  enum class kind { boolean, integer, single, real };
  struct item
  {
    std::string name;
    std::function<double()> read;
    kind type;
    bool pinned = true;
    mutable std::array<double, 32> samples = {};
    mutable std::size_t count = 0, next = 0;

    void format(double number, char* text, std::size_t size) const;
    void plot(double number, ui_draw& draw, ui_dimension area, ui_color color) const;
  };

  std::vector<item> m_items;
  std::vector<std::size_t> m_visible;
  bool m_all = false;
  int m_cursor = -1;
  int m_pinned = 0;

  int current_index() const override { return m_cursor; }
  void select_index(int index) override;
  void press(int index, ui_dimension area, const ui_mouse& mouse) override;
  void draw_row(ui_draw& draw, const ui_style& style, ui_dimension area, int index) const override;
  void show_all(bool all);
  void toggle(int index);

  std::size_t find(const std::string& name) const;
  bool bind(const std::string& name, kind type, std::function<double()> read);
  bool set_pinned(const std::string& name, bool pinned);
  void refresh();
};
