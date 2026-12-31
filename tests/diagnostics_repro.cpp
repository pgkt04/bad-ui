#include "../src/ui_diagnostics.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
bool near(float a, float b)
{
  return std::fabs(a - b) < 0.001f;
}

struct trace_draw : ui_draw
{
  struct fill { ui_dimension area; ui_color color; };
  std::vector<fill> fills;
  std::string labels;
  const void* texture = nullptr;
  ui_dimension dest, uv;
  bool native = true;

  void reset()
  {
    fills.clear();
    labels.clear();
    texture = nullptr;
  }

  bool shows(const char* text) const { return labels.find(text) != std::string::npos; }

  ui_color at(float x, float y) const
  {
    for (auto i = fills.rbegin(); i != fills.rend(); ++i)
    {
      auto& a = i->area;
      if (x >= a.m_x && x < a.m_x + a.m_w && y >= a.m_y && y < a.m_y + a.m_h)
        return i->color;
    }
    assert(false);
    return {};
  }

  bool draw_texture(const void* handle, ui_dimension bounds, ui_dimension source) override
  {
    texture = handle;
    dest = bounds;
    uv = source;
    return native;
  }

  void impl_draw_line(float x0, float y0, float x1, float y1, ui_color) override
  {
    assert(std::isfinite(x0) && std::isfinite(y0) && std::isfinite(x1) && std::isfinite(y1));
  }

  void impl_draw_rectangle(ui_dimension area, ui_color color) override
  {
    assert(area.m_w > 0.f && area.m_h > 0.f);
    fills.push_back({area, color});
  }

  void impl_draw_text(const char* text, float, float, ui_color) override
  {
    labels += text;
    labels += '\n';
  }
};

bool pointer(ui_object& control, float x, float y, float wheel = 0.f, bool down = false)
{
  ui_input input = {};
  input.mouse.pos_x = x;
  input.mouse.pos_y = y;
  input.mouse.wheel_delta = wheel;
  input.mouse.buttons[ui_button_left] = down;
  control.input(input);
  return input.handled;
}
}

int main()
{
  auto draw = std::make_shared<trace_draw>();
  auto style = std::make_shared<ui_style>();
  style->m_metrics = draw;
  style->m_padding = 5.f;
  style->m_control_height = 15.f;
  style->m_font = {"Tahoma", 13};
  style->m_foreground = {0, 0, 0, 255};
  style->m_accent = {210, 60, 40, 255};
  style->m_text = {255, 255, 255, 255};
  auto nan = std::numeric_limits<float>::quiet_NaN();
  auto huge = (std::numeric_limits<float>::max)();

  ui_histogram histogram(4, 4, 40.f);
  histogram.think(style);
  histogram.set_dimensions({0, 0, 405, 105});
  histogram.render(draw);
  assert(draw->shows("0 frames"));
  for (float ms : {5.f, 10.f, 39.9f, 40.f, huge, 0.f, -1.f, nan, std::numeric_limits<float>::infinity()})
    histogram.add_frame(ms);
  assert(histogram.sample_count() == 4 && histogram.bin_count() == 5);
  assert(histogram.bin_size(0) == 0 && histogram.bin_size(1) == 1);
  assert(histogram.bin_size(3) == 1 && histogram.bin_size(4) == 2);
  pointer(histogram, 390, 50);
  draw->reset();
  histogram.render(draw);
  assert(draw->shows("2 frames") && draw->shows(">= 40 ms"));
  histogram.add_frame(0.1f);
  histogram.add_frame(0.2f);
  histogram.add_frame(0.3f);
  assert(histogram.bin_size(0) == 3 && histogram.bin_size(4) == 1);
  histogram.clear();
  histogram.add_frame(20.f);
  assert(histogram.sample_count() == 1 && histogram.bin_size(2) == 1 && histogram.bin_size(4) == 0);
  ui_histogram disabled(0);
  disabled.add_frame(17.f);
  assert(disabled.sample_count() == 0);

  ui_profiler profiler;
  profiler.think(style);
  profiler.set_dimensions({0, 0, 445, 165});
  profiler.begin_frame();
  profiler.add_gpu("Invalid", -1., 3.);
  profiler.add_cpu("Invalid", 1., nan);
  profiler.add_cpu("Invalid", 1., 0.);
  auto max_time = (std::numeric_limits<double>::max)();
  profiler.add_gpu("Invalid", max_time, max_time);
  assert(profiler.span_count() == 0);
  draw->reset();
  profiler.render(draw);
  assert(draw->shows("No spans") && !pointer(profiler, 120, 68, 40.f));
  profiler.add_gpu("Finish", 8., 2.);
  char label[] = "Step";
  profiler.add_cpu(label, 1.125, 2.25);
  label[0] = 'X';
  profiler.add_cpu("Physics", 0., 6.);
  pointer(profiler, 120, 68);
  draw->reset();
  profiler.render(draw);
  assert(draw->shows("Step") && draw->shows("Physics") && draw->shows("Finish"));
  assert(draw->shows("2.25 ms @ 1.125 ms"));
  assert(pointer(profiler, 120, 68, 40.f));
  draw->reset();
  profiler.render(draw);
  assert(draw->shows("2.25 ms @ 1.125 ms") && !draw->shows("Finish"));
  assert(pointer(profiler, 120, 68, 0.f, true));
  assert(pointer(profiler, -600, 68));
  pointer(profiler, 375, 115);
  draw->reset();
  profiler.render(draw);
  assert(draw->shows("2 ms @ 8 ms"));
  profiler.reset_view();
  assert(!pointer(profiler, 120, 68, -40.f));
  profiler.begin_frame();
  {
    ui_cpu_scope outer(profiler, "Update");
    ui_cpu_scope inner(profiler, "Cull");
  }
  assert(profiler.span_count() == 2);
  profiler.begin_frame();
  assert(profiler.span_count() == 0);

  ui_texture_view texture;
  texture.think(style);
  texture.set_dimensions({0, 0, 405, 180});
  draw->reset();
  texture.render(draw);
  assert(draw->shows("No image"));
  const unsigned char pixels[] = {
    255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 0, 0,
    0, 0, 255, 128, 255, 128, 0, 255, 0, 0, 0, 0
  };
  texture.set_rgba8(pixels, 2, 2, 12, pixels);
  texture.render(draw);
  assert(draw->texture == pixels && near(draw->dest.m_x, 120) && near(draw->dest.m_y, 20));
  assert(near(draw->dest.m_w, 160) && near(draw->dest.m_h, 160));
  assert(near(draw->uv.m_w, 1.f) && near(draw->uv.m_h, 1.f));
  draw->push_clip({160, 60, 100, 80});
  texture.render(draw);
  assert(near(draw->dest.m_x, 160) && near(draw->dest.m_w, 100));
  assert(near(draw->uv.m_x, 0.25f) && near(draw->uv.m_y, 0.25f));
  assert(near(draw->uv.m_w, 0.625f) && near(draw->uv.m_h, 0.5f));
  draw->pop_clip();
  draw->reset();
  draw->push_clip({0, 0, 100, 180});
  texture.render(draw);
  assert(!draw->texture);
  draw->pop_clip();
  assert(pointer(texture, 200, 100, 40.f));
  texture.set_rgba8(pixels, 2, 2, 12, pixels);
  texture.render(draw);
  assert(near(draw->uv.m_y + 0.5f * draw->uv.m_h, 0.5f) && draw->uv.m_h < 1.f);
  assert(pointer(texture, 200, 100, 0.f, true));
  assert(pointer(texture, 200, 220));
  texture.render(draw);
  assert(near(draw->uv.m_y, 0.f));
  texture.reset_view();
  draw->native = false;
  draw->reset();
  pointer(texture, 240, 140);
  texture.render(draw);
  assert(draw->texture == pixels && draw->shows("(1, 1)  RGBA 255 128 0 255"));
  auto orange = draw->at(240, 140);
  assert(orange.m_r == 255.f && orange.m_g == 128.f && orange.m_b == 0.f);
  assert(near(draw->at(160, 140).m_b, 128.f));
  float depth[] = {-1.f, 2.f, nan, 0.25f};
  texture.set_depth(depth, 2, 2);
  draw->reset();
  texture.render(draw);
  assert(draw->shows("(1, 1)  Z 0.25"));
  assert(draw->at(160, 60).m_r == 0 && draw->at(240, 60).m_r == 255);
  assert(draw->at(160, 140).m_r == 255 && draw->at(160, 140).m_b == 255);
  assert(near(draw->at(240, 140).m_g, 63.75f));
  texture.set_texture(pixels, 2, 2);
  draw->reset();
  texture.render(draw);
  assert(draw->shows("unavailable"));
  texture.set_rgba8(pixels, 2, 2, 4);
  draw->reset();
  texture.render(draw);
  ui_dimension clip;
  assert(draw->shows("No image") && !draw->get_clip(clip));
  std::puts("PASS: frame bins, timeline tracks and navigation, native clipping and CPU pixel inspection");
}
