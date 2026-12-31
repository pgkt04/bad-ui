#pragma once

#include "ui_defs.h"
#include "ui_style.h"
#include "ui_draw.h"
#include <memory>
#include <functional>
#include <string>
#include <vector>

class ui_form;

class ui_object
{
  friend class ui_form;
  ui_object* m_parent = nullptr;
  bool m_visible = true;
  bool m_enabled = true;
  bool m_focusable = false;
  bool m_focused = false;
  bool m_hovered = false;
  bool m_layout_dirty = true;
  bool m_inline = false;
  float m_width = 0.f;
  float m_spacing = -1.f;
  ui_align m_alignment = ui_align::left;
  std::function<void()> m_change, m_enter;
  std::function<void(bool)> m_hover, m_focus;
  std::string m_tooltip;
  std::vector<std::pair<std::string, std::function<void()>>> m_menu;
  ui_form* form();
  ui_dimension m_dimensions;
  ui_dimension m_parent_dimensions;

  bool m_dynamic;
  bool m_autofill; /// autofill automatically stretches the dynamic area to the size of its children if it is a dynamic type
  bool m_is_tab;
  bool m_is_group;
  bool m_is_col;
  bool m_selected;
  bool m_render_last;

  std::shared_ptr<ui_style> m_style;
  ui_font m_font;
  float m_tab_height = 0.f;
  ui_input m_input;

  bool m_mouse_was_down;

protected:
  ui_font ui_style::*m_font_role = &ui_style::m_font;
  void notify_change();
  void notify_enter();
  virtual void focus_changed(bool) {}

  // Tracks the left button state as seen by this object and reports whether
  // this event is a fresh press (up -> down transition). Interactions must
  // only start on a fresh press, so a button held down since a previous event
  // (e.g. a drag started on another control) cannot start a new one here.
  // Call once per input pass, before acting on the button state.
  bool take_fresh_press(ui_input& input);

public:

  /// Constructors / deconstructors

  ui_object();
  virtual ~ui_object() = default;

  bool get_visible() const { return m_visible; }
  bool get_enabled() const { return m_enabled; }
  void set_visible(bool visible);
  void set_enabled(bool enabled);
  void set_focusable(bool value) { m_focusable = value; }
  bool get_focusable() const { return m_focusable; }
  bool get_focused() const { return m_focused; }
  bool get_hovered() const { return m_hovered; }
  void focus();
  void blur();
  virtual bool accepts_tab() const { return false; }
  virtual void cancel_input();
  virtual bool children_active() const { return true; }
  virtual ui_dimension hit_area();
  virtual bool popup_hit(const ui_mouse&) const { return false; }
  void set_inline(bool value = true) { if (m_inline != value) { m_inline = value; invalidate_layout(); } }
  bool get_inline() const { return m_inline; }
  void set_width(float width) { if (m_width != width) { m_width = width; invalidate_layout(); } }
  float get_width() const { return m_width; }
  void set_auto_width(bool value = true) { set_width(value ? -1.f : 0.f); }
  void set_alignment(ui_align value) { if (m_alignment != value) { m_alignment = value; invalidate_layout(); } }
  ui_align get_alignment() const { return m_alignment; }
  void set_spacing(float gap) { if (m_spacing != gap) { m_spacing = gap; invalidate_layout(); } }
  float get_spacing() const { return m_spacing; }
  void set_parent(ui_object* parent);
  ui_object* get_parent() const { return m_parent; }
  void invalidate_layout();
  bool layout_dirty() const { return m_layout_dirty; }
  void layout_clean() { m_layout_dirty = false; }
  void on_change(std::function<void()> cb) { m_change = std::move(cb); }
  void on_enter(std::function<void()> cb) { m_enter = std::move(cb); }
  void on_focus(std::function<void(bool)> cb) { m_focus = std::move(cb); }
  void on_hover(std::function<void(bool)> cb) { m_hover = std::move(cb); }
  void set_tooltip(std::string text) { m_tooltip = std::move(text); }
  void context_action(std::string label, std::function<void()> action)
  {
    m_menu.emplace_back(std::move(label), std::move(action));
  }

  /// Getter / Setters

  bool get_is_tab();
  void set_is_tab(bool is_tab);

  bool get_is_group();
  void set_is_group(bool is_group);

  bool get_is_col();
  void set_is_col(bool is_col);

  bool get_dynamic();
  void set_dynamic(bool dynamic);

  bool get_autofill();
  void set_autofill(bool autofill);

  bool get_render_last();
  void set_render_last(bool render_last);

  bool get_selected() const;
  void set_selected(bool selected);

  ui_dimension get_dimensions() const;
  void set_dimensions(ui_dimension dimension);

  ui_dimension get_parent_dimensions() const;
  void set_parent_dimensions(ui_dimension dimension);

  std::shared_ptr<ui_style> get_style() const;
  void set_style(std::shared_ptr<ui_style> style);

  void set_font(ui_font font) { m_font = font; invalidate_layout(); }
  void set_font_size(int size) { m_font.m_size = size; invalidate_layout(); }
  ui_font get_font(const ui_style& style) const;
  virtual float get_row_height(const ui_style& style) const;
  float get_tab_height() const { return m_tab_height; }
  void set_tab_height(float height) { m_tab_height = height; }

  const ui_input& get_input() const;
  void set_input(const ui_input& input);

  /// All functions below must be called by user
  virtual void input(ui_input& input) = 0;
  virtual bool think(std::shared_ptr<ui_style> style_ptr) = 0;
  virtual void render(std::shared_ptr<ui_draw> draw_ptr) = 0;

  virtual float get_min_width(std::shared_ptr<ui_style> style);
};
