#pragma once

#include "ui_control.h"

#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

class ui_diagnostic_view : public ui_control
{
  float m_zoom = 1.f;
  float m_center_x = 0.5f, m_center_y = 0.5f;
  bool m_dragging = false;

protected:
  struct view
  {
    ui_dimension area;
    float width, height;
  };
  ui_mouse m_mouse = {};
  float m_height;

  explicit ui_diagnostic_view(float height) : m_height(height) {}
  virtual view layout(const ui_style& style) = 0;
  ui_dimension project(view v) const;

public:
  float zoom() const { return m_zoom; }
  void reset_view();
  void cancel_input() override;
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& input) override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};

class ui_profiler : public ui_diagnostic_view
{
  friend class ui_cpu_scope;
  using clock = std::chrono::steady_clock;
  struct span
  {
    std::string label;
    double start_ms, duration_ms;
    bool gpu;
    std::size_t track;
  };
  clock::time_point m_epoch = clock::now();
  std::vector<span> m_spans;
  std::vector<std::size_t> m_order;
  std::vector<double> m_tracks;
  std::size_t m_rows[2] = {};
  double m_end_ms = 0.;
  bool m_dirty = false;

  std::size_t append(const char* label, double start_ms, double duration_ms, bool gpu);
  void arrange();
  view layout(const ui_style& style) override;

public:
  explicit ui_profiler(float height = 110.f) : ui_diagnostic_view(height) {}

  // Spans use nonnegative millisecond offsets from begin_frame(). Labels are copied.
  void begin_frame();
  void add_cpu(const char* label, double start_ms, double duration_ms);
  void add_gpu(const char* label, double start_ms, double duration_ms);
  std::size_t span_count() const { return m_order.size(); }
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_row_height(const ui_style& style) const override;
};

// Complete all scopes on the UI thread before rendering or starting the next frame.
class ui_cpu_scope
{
  ui_profiler& m_profiler;
  std::size_t m_index;
  ui_profiler::clock::time_point m_start;

public:
  ui_cpu_scope(ui_profiler& profiler, const char* label);
  ~ui_cpu_scope();
  ui_cpu_scope(const ui_cpu_scope&) = delete;
  ui_cpu_scope& operator=(const ui_cpu_scope&) = delete;
};

class ui_histogram : public ui_control
{
  std::vector<std::size_t> m_history, m_bins;
  std::size_t m_next = 0, m_count = 0;
  float m_limit_ms, m_height;
  ui_mouse m_mouse = {};

public:
  explicit ui_histogram(std::size_t capacity = 240, int bins = 20, float limit_ms = 40.f, float height = 105.f);
  void add_frame(float milliseconds);
  void clear();
  std::size_t sample_count() const { return m_count; }
  // The last bin collects frames at or above limit_ms.
  std::size_t bin_count() const { return m_bins.size(); }
  std::size_t bin_size(std::size_t index) const { return m_bins[index]; }
  bool think(std::shared_ptr<ui_style> style) override;
  void input(ui_input& input) override;
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_row_height(const ui_style& style) const override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
};

class ui_texture_view : public ui_diagnostic_view
{
  const void* m_native = nullptr;
  const unsigned char* m_pixels = nullptr;
  int m_width_px = 0, m_height_px = 0;
  std::size_t m_stride = 0;
  bool m_depth = false;

  void set_source(const void* native, const void* pixels, int width, int height, std::size_t stride, bool depth);
  const unsigned char* pixel(int x, int y) const;
  void draw_pixels(ui_draw& draw, ui_dimension image, ui_dimension uv, ui_color background) const;
  view layout(const ui_style& style) override;

public:
  explicit ui_texture_view(float height = 154.f) : ui_diagnostic_view(height) {}

  // Borrowed until replaced or cleared. Top-down rows, straight RGBA or float depth;
  // zero stride means tightly packed. Pixels also supply readback for a native texture.
  void set_rgba8(const void* pixels, int width, int height, std::size_t stride_bytes = 0, const void* native = nullptr);
  void set_depth(const float* pixels, int width, int height, std::size_t stride_bytes = 0, const void* native = nullptr);
  void set_texture(const void* native, int width, int height);
  void clear();
  void render(std::shared_ptr<ui_draw> draw) override;
  float get_row_height(const ui_style& style) const override;
};
