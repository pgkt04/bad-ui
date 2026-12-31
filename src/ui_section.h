#pragma once

#include "ui_parent.h"
#include <string>

class ui_section : public ui_parent
{
  std::string m_name;
  bool m_expanded;
  bool m_pressed = false;
  float m_header_height = 0.f;

public:
  explicit ui_section(const char* name, bool expanded = true);
  const std::string& id() const { return m_name; }
  bool get_expanded() const { return m_expanded; }
  void set_expanded(bool expanded);
  bool children_active() const override { return m_expanded; }
  ui_dimension hit_area() override;
  float get_row_height(const ui_style& style) const override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
  void cancel_input() override;
  void input(ui_input& input) override;
  bool think(std::shared_ptr<ui_style> style) override;
  void render(std::shared_ptr<ui_draw> draw) override;
};
