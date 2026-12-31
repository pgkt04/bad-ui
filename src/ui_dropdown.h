#pragma once

#include "ui_control.h"

class ui_dropdown : public ui_field
{
  const char** m_items;
  int m_item_count;
  int* m_selected;
  bool m_open;
  bool m_pressed;
  int m_highlight = 0;

  void focus_changed(bool focused) override;
  void set_open(bool open);
  void choose(int index);

public:
  ui_dropdown(const char* name, const char** items, int item_count, int* selected);
  void cancel_input() override;
  bool popup_hit(const ui_mouse& mouse) const override;
  virtual bool think(std::shared_ptr<ui_style> style_ptr) override;
  virtual void input(ui_input& input) override;
  virtual void render(std::shared_ptr<ui_draw> draw_ptr) override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};
