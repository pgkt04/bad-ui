#pragma once

#include "ui_control.h"

class ui_tab;
class ui_group;
class ui_section;
class ui_button;
class ui_checkbox;
class ui_slider;
class ui_dropdown;
class ui_color_picker;
class ui_text;
class ui_separator;
class ui_text_input;
class ui_input_float;
class ui_input_int;
class ui_drag_float;
class ui_drag_int;
class ui_vec2;
class ui_vec3;
class ui_vec4;
class ui_progress;
class ui_keybind;
class ui_plot;

class ui_custom : public ui_control
{
public:
  using painter = std::function<void(ui_draw&, ui_dimension, const ui_style&)>;
  using handler = std::function<void(ui_input&, ui_dimension)>;

  ui_custom(float height, painter paint, handler handle = {});
  float get_row_height(const ui_style& style) const override;
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& event) override;
  void render(std::shared_ptr<ui_draw> draw) override;

private:
  float m_height;
  painter m_paint;
  handler m_handle;
};

class ui_builder
{
public:
  virtual ~ui_builder() = default;
  virtual void push(std::shared_ptr<ui_object> object) = 0;

  // The container owns the control. References expire when it is removed.
  template<class T, class... Args>
  T& add(Args&&... args)
  {
    auto control = std::make_shared<T>(std::forward<Args>(args)...);
    auto& result = *control;
    push(std::move(control));
    return result;
  }

  ui_tab& tab(const char* name);
  ui_group& group(bool visible = true);
  ui_section& group(const char* name, bool expanded = true);
  ui_text& text(const char* label, ui_font font = {});
  ui_separator& separator(const char* name = nullptr);
  ui_button& button(const char* name, std::function<void()> callback);
  ui_checkbox& checkbox(const char* name, bool* checked);
  ui_slider& slider(const char* name, float* value, float low = 0.f, float high = 1.f);
  ui_slider& slider(const char* name, int* value, int low, int high);
  ui_dropdown& dropdown(const char* name, const char** items, int count, int* selected);
  ui_color_picker& color_picker(const char* name, ui_color* value);
  ui_text_input& input_text(const char* name, std::string* value);
  ui_input_float& input_float(const char* name, float* value);
  ui_input_int& input_int(const char* name, int* value);
  ui_drag_float& drag_float(const char* name, float* value, float speed = 0.1f);
  ui_drag_int& drag_int(const char* name, int* value, float speed = 1.f);
  ui_vec2& vec2(const char* name, float* values, float speed = 0.1f);
  ui_vec3& vec3(const char* name, float* values, float speed = 0.1f);
  ui_vec4& vec4(const char* name, float* values, float speed = 0.1f);
  ui_keybind& keybind(const char* name, int* key);
  ui_progress& progress(const char* name, const float* value, float maximum = 1.f);
  ui_plot& plot(const char* name, std::size_t capacity = 240, float height = 110.f, const char* unit = "");
  ui_custom& custom(float height, ui_custom::painter paint, ui_custom::handler handle = {});
};
