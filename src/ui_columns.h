#pragma once

#include "ui_parent.h"

class ui_column : public ui_parent
{
  bool m_framed;
  ui_dimension content_area() const override;

public:
  ui_column(bool visible);
  void push(std::shared_ptr<ui_object> object) override;
  void input(ui_input& input) override;
  bool think(std::shared_ptr<ui_style> style_ptr) override;
  void render(std::shared_ptr<ui_draw> draw_ptr) override;
  float get_row_height(const ui_style& style) const override;
};
