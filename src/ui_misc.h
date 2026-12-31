#pragma once

#include "ui_control.h"

#include <cstddef>

class ui_keybind : public ui_field
{
  int* m_key;
  bool m_capturing = false;

  void focus_changed(bool focused) override;
  void bind(int key);

public:
  ui_keybind(const char* name, int* key);
  bool capturing() const { return m_capturing; }
  bool accepts_tab() const override { return m_capturing; }
  void cancel_input() override;
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& input) override;
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};

class ui_progress : public ui_field
{
  const float* m_value;
  float m_maximum;

public:
  ui_progress(const char* name, const float* value, float maximum = 1.f);
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input&) override {}
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};

class ui_memory_view : public ui_control
{
  const unsigned char* m_data = nullptr;
  std::size_t m_size = 0;
  std::size_t m_offset = 0;
  std::size_t m_rows;
  std::size_t m_columns = 1;
  std::size_t m_first = 0;
  std::size_t m_metrics_key = 0;
  float m_partial = 0.f;
  float m_height = 0.f;
  float m_gutter = 0.f;
  float m_hex = 0.f;
  float m_ascii = 0.f;
  float m_drag_offset = 0.f;
  bool m_dragging = false;

  std::size_t row_count() const;
  std::size_t last_top() const;
  ui_dimension thumb(ui_dimension track) const;
  void focus_changed(bool focused) override;
  void scroll(float delta);
  void key_input(ui_input& input);
  void choose(std::size_t offset);

public:
  // Borrows size bytes until replacement or destruction. Readouts use native byte order.
  ui_memory_view(const void* data, std::size_t size, int rows = 8);
  void set_buffer(const void* data, std::size_t size);
  void select(std::size_t offset);
  std::size_t offset() const { return m_offset; }
  void cancel_input() override;
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& input) override;
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
  float get_row_height(const ui_style& style) const override;
};
