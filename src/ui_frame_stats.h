#pragma once

#include "ui_control.h"

#include <cstddef>
#include <vector>

class ui_frame_stats : public ui_control
{
  std::vector<float> m_frames;
  float m_budget_ms;
  std::size_t m_next = 0;
  std::size_t m_count = 0;
  std::size_t m_over_budget = 0;
  double m_total_ms = 0.;
  float m_worst_ms = 0.f;

public:
  explicit ui_frame_stats(std::size_t capacity = 240, float budget_ms = 1000.f / 60.f);

  void add_frame(float milliseconds);
  void clear();
  std::size_t sample_count() const { return m_count; }
  float fps() const;
  float mean_ms() const;
  float worst_ms() const { return m_worst_ms; }
  std::size_t over_budget() const { return m_over_budget; }

  bool think(std::shared_ptr<ui_style> style_ptr) override;
  void input(ui_input&) override {}
  void render(std::shared_ptr<ui_draw> draw_ptr) override;
  float get_row_height(const ui_style& style) const override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};
