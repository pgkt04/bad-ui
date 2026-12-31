#pragma once

#include "ui_defs.h"
#include "ui_object.h"

class ui_control : public ui_object
{
};

class ui_field : public ui_control
{
  ui_font m_value_font;

protected:
  const char* m_name;

  explicit ui_field(const char* name) : m_name(name) {}

  float label_width(const ui_style& style) const
  {
    if (!m_name || !*m_name)
      return 0.f;
    auto width = style.measure_text(m_name, get_font(style)) + style.m_padding;
    return width > 100.f ? width : 100.f;
  }

  ui_dimension field_area(const ui_style& style, float reserve = 0.f) const
  {
    auto area = get_dimensions();
    auto label = label_width(style);
    area.m_w -= style.m_padding + reserve;
    if (area.m_w > label)
    {
      area.m_x += label;
      area.m_w -= label;
    }
    if (area.m_w < 0.f)
      area.m_w = 0.f;
    return area;
  }

public:
  void set_value_font(ui_font font) { m_value_font = font; invalidate_layout(); }

  ui_font get_value_font(const ui_style& style) const
  {
    return m_value_font.resolve(style.m_value_font.resolve(get_font(style)));
  }

  float get_row_height(const ui_style& style) const override
  {
    auto label = ui_object::get_row_height(style);
    auto value = style.line_height(get_value_font(style));
    return label > value ? label : value;
  }
};