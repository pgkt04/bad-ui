#pragma once

#include "ui_draw.h"
#include <memory>

class ui_style
{
public:
  ui_color m_background;
  ui_color m_foreground;
  ui_color m_accent;
  ui_color m_text;
  ui_color m_border;
  ui_font m_font = {"Tahoma", 13};
  ui_font m_title_font;
  ui_font m_tab_font;
  ui_font m_value_font;
  std::shared_ptr<ui_draw> m_metrics;
  float m_window_title_height = 15.f;
  bool m_window_rounding_enabled = false;
  float m_window_rounding = 0.f;
  bool m_window_resize_enabled = false;
  // Minimum window size while resizing. With m_window_min_dynamic (default)
  // the form additionally clamps its width to what the currently selected
  // tab's content needs, since there is no horizontal scrolling. Set it to
  // false to only enforce the static values below.
  bool m_window_min_dynamic = true;
  float m_window_min_width = 220.f;
  float m_window_min_height = 160.f;
  bool m_hide_os_cursor = false;
  bool m_group_rounding_enabled = false;
  float m_group_rounding = 0.f;
  float m_padding = 5.f;
  float m_control_height = 15.f;

  ui_color text_tint(float weight) const
  {
    return ui_color(m_foreground.m_r + (m_text.m_r - m_foreground.m_r) * weight,
      m_foreground.m_g + (m_text.m_g - m_foreground.m_g) * weight,
      m_foreground.m_b + (m_text.m_b - m_foreground.m_b) * weight, m_text.m_a);
  }

  float line_height(ui_font font) const
  {
    return m_metrics ? m_metrics->line_height(font) : static_cast<float>(font.m_size + 2);
  }

  float measure_text(const char* text, ui_font font) const
  {
    if (!text)
      return 0.f;
    if (m_metrics)
      return m_metrics->measure_text(text, font);
    return static_cast<float>(std::strlen(text)) * (8.f / 13.f) * font.m_size;
  }
};
