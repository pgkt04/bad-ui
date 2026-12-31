#pragma once

#include "ui_draw.h"
#include <memory>

// Bind the same adapter for measurement and drawing. Feed input through to_logical once.
class ui_scaled_draw : public ui_draw
{
  std::shared_ptr<ui_draw> m_target;
  float m_scale;
  ui_font m_font;
  bool m_clipped = false;

  ui_dimension pixels(ui_dimension area) const
  {
    return {area.m_x * m_scale, area.m_y * m_scale, area.m_w * m_scale, area.m_h * m_scale};
  }

  void impl_draw_line(float x0, float y0, float x1, float y1, ui_color color) override
  {
    m_target->draw_line(x0 * m_scale, y0 * m_scale, x1 * m_scale, y1 * m_scale, color);
  }

  void impl_draw_rectangle(ui_dimension area, ui_color color) override
  {
    m_target->draw_rectangle(pixels(area), color);
  }

  float apply_font(ui_font font) override
  {
    font.m_size = static_cast<int>(std::fmax(1.f, std::round(font.m_size * m_scale)));
    m_font = font;
    return m_target->line_height(font) / m_scale;
  }

  void impl_draw_text(const char* text, float x, float y, ui_color color) override
  {
    m_target->draw_text(text, x * m_scale, y * m_scale, color, m_font);
  }

  float impl_measure_text(const char* text) override
  {
    return m_target->measure_text(text, m_font) / m_scale;
  }

  void apply_clip(const ui_dimension* area) override
  {
    if (m_clipped)
      m_target->pop_clip();
    m_clipped = area != nullptr;
    if (area)
      m_target->push_clip(pixels(*area));
  }

public:
  ui_scaled_draw(std::shared_ptr<ui_draw> target, float scale)
    : m_target(std::move(target)), m_scale(scale > 0.f && std::isfinite(scale) ? scale : 1.f) {}

  float scale() const { return m_scale; }
  ui_dimension to_logical(ui_dimension area) const
  {
    return {area.m_x / m_scale, area.m_y / m_scale, area.m_w / m_scale, area.m_h / m_scale};
  }

  ui_mouse to_logical(ui_mouse mouse) const
  {
    mouse.pos_x /= m_scale;
    mouse.pos_y /= m_scale;
    return mouse;
  }

  bool draw_texture(const void* texture, ui_dimension dest, ui_dimension uv) override
  {
    return m_target->draw_texture(texture, pixels(dest), uv);
  }
};
