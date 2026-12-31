#pragma once

#include "ui_parent.h"
#include <string>

class ui_tab : public ui_parent
{
  std::string m_name;
  bool m_button_pressed = false;
  ui_dimension content_area() const override;

public:
  ui_tab(const char* name);
  float get_button_width(const ui_style& style) const;
  void push(std::shared_ptr<ui_object> object) override;
  bool children_active() const override { return get_selected(); }
  ui_dimension hit_area() override;
  void cancel_input() override;
  bool think(std::shared_ptr<ui_style> style_ptr) override;
  void input(ui_input& input) override;
  void render(std::shared_ptr<ui_draw> draw_ptr) override;
};
