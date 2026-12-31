#pragma once

#include "ui_control.h"

class ui_color_picker : public ui_field
{
  ui_color* m_color;
  bool m_open;
  bool m_pressed;
  int m_drag_mode;
  float m_hue;
  float m_saturation;
  float m_value;
  int m_channel;
  ui_color m_original, m_last_color;

  void focus_changed(bool focused) override;
  void set_open(bool open);
  void color_changed();
  void key_input(ui_input& input);

public:
  ui_color_picker(const char* name, ui_color* color);
  void cancel_input() override;
  bool popup_hit(const ui_mouse& mouse) const override;
  virtual bool think(std::shared_ptr<ui_style> style_ptr) override;
  virtual void input(ui_input& input) override;
  virtual void render(std::shared_ptr<ui_draw> draw_ptr) override;
  virtual float get_min_width(std::shared_ptr<ui_style> style) override;
};
