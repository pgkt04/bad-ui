#pragma once

#include "ui_control.h"
#include <cstddef>
#include <vector>

class ui_plot : public ui_control
{
  const char* m_name;
  const char* m_unit;
  float m_height;
  float m_reference;
  std::vector<float> m_samples;
  std::size_t m_first = 0;
  std::size_t m_count = 0;
  ui_mouse m_mouse = {};

  std::size_t draw_graph(ui_draw& draw, const ui_style& style, ui_dimension area, ui_font font, float row) const;

public:
  explicit ui_plot(const char* name, std::size_t capacity = 240, float height = 110.f, const char* unit = "");

  void add_sample(float value);
  void clear();
  void set_reference(float value) { m_reference = value; }
  std::size_t sample_count() const { return m_count; }
  // Oldest first, for indices below sample_count().
  float sample(std::size_t index) const;

  float get_row_height(const ui_style& style) const override;
  bool think(std::shared_ptr<ui_style> style_ptr) override;
  void input(ui_input& input) override;
  void render(std::shared_ptr<ui_draw> draw_ptr) override;
};
