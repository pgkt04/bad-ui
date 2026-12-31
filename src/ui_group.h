#pragma once

#include "ui_parent.h"
#include "ui_columns.h"

class ui_group : public ui_parent
{
  bool m_framed;

public:
  ui_group(bool visible);
  void split();
  void push(std::shared_ptr<ui_object> object) override;
  void add_child(std::shared_ptr<ui_object> object) override;
  bool remove(ui_object& child) override;
  void input(ui_input& input) override;
  bool think(std::shared_ptr<ui_style> style_ptr) override;
  void render(std::shared_ptr<ui_draw> draw_ptr) override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
  float get_row_height(const ui_style& style) const override;
};
