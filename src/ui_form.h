#pragma once

#include "ui_defs.h"
#include "ui_style.h"
#include "ui_draw.h"
#include "ui_object.h"
#include "ui_parent.h"
#include <vector>
#include <memory>
#include <chrono>

class ui_form : public ui_parent
{
  friend class ui_object;
  std::shared_ptr<ui_object> m_focus_owner;
  std::shared_ptr<ui_object> m_hover_owner;
  std::shared_ptr<ui_object> m_menu_owner;
  std::chrono::steady_clock::time_point m_hover_start;
  ui_dimension m_menu_area;
  int m_menu_index = 0;
  bool m_right_down = false;
  bool m_menu_press = false;
  bool m_capture = false;
  bool m_docked = false;
  bool m_closable = false;
  bool m_close_pressed = false;
  ui_dimension close_area() const;
  bool m_draw_cursor = true;
  bool m_keyboard_focus = false;
  bool m_inside = false;
  std::size_t m_layout_key = 0;
  float m_min_width = 0.f, m_min_height = 0.f;
  float menu_row_height() const;
  std::vector<std::shared_ptr<ui_object>> focus_order() const;
  void forget(ui_object& object);
  void focus_control(ui_object* object);
  void update_focus(std::shared_ptr<ui_object> next);
  void update_hover(std::shared_ptr<ui_object> next);
  void keyboard_input(ui_input& input);
  bool menu_input(ui_input& input, bool left, bool right);
  void render_overlays(ui_draw& draw);
  const char* m_title;
  float m_title_height = 0.f;

  /// mouse caching for drag handling
  ui_mouse m_mouse;
  ui_mouse m_last_mouse;
  bool m_resizing;
  // Offset between the cursor and the window's bottom-right corner when the
  // resize started. Resizing tracks the cursor absolutely with this anchor
  // instead of accumulating per-frame deltas, so a drag clamped at the
  // minimum size does not jitter and only resumes once the cursor is back at
  // the corner.
  float m_resize_anchor_x;
  float m_resize_anchor_y;

public:
  ui_form(ui_dimension dimensions, const char* title, int tab_setting = 0, bool depth_enable = false);
  ~ui_form();

  void clear_focus();
  void pointer_leave();
  bool popup_hit(const ui_mouse& mouse) const override;
  void cancel_input() override;
  bool wants_mouse() const;
  bool wants_keyboard() const;
  void set_docked(bool docked);
  void set_closable(bool closable);
  bool close_hit(const ui_mouse& mouse) const;
  void set_draw_cursor(bool draw);
  const char* title() const { return m_title; }
  float title_height() const { return m_title_height; }
  void push(std::shared_ptr<ui_object> object) override;
  virtual bool think(std::shared_ptr<ui_style> style_ptr) override;
  virtual void input(ui_input& input) override;
  virtual void render(std::shared_ptr<ui_draw> draw_ptr) override;
};
