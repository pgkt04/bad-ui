#pragma once

#include "ui_control.h"

class ui_slider : public ui_field
{
  float* m_float;
  int* m_integer;
  double m_low, m_high;
  bool m_show_value;
  char m_labels[2][32];

  ui_slider(const char* name, float* real, int* integer, double low, double high, bool show_value);
  double value() const;
  void assign(double next);
  void format(char (&label)[32], double number) const;
  float value_space(const ui_style& style) const;
  void focus_changed(bool focused) override;

public:
  ui_slider(const char* name, float* value, bool show_value = true);
  ui_slider(const char* name, float* value, float low, float high, bool show_value = true);
  ui_slider(const char* name, int* value, int low, int high, bool show_value = true);
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& event) override;
  void cancel_input() override;
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_row_height(const ui_style& style) const override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};
