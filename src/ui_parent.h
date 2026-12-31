#pragma once

#include "ui_builder.h"
#include "ui_object.h"
#include <vector>

class ui_parent : public ui_object, public ui_builder
{
  std::vector<std::shared_ptr<ui_object>> m_children;
  std::size_t m_generation = 0;
  std::size_t m_layout_key = 0;
  float m_layout_title = 0.f;
  float m_layout_tab = 0.f;
  ui_object* m_last_tab = nullptr;
  float m_scroll_offset = 0.f;
  float m_content_height = 0.f;
  bool m_scroll_dragging = false;
  float m_scroll_drag_offset = 0.f;
  bool m_scroll_enabled = false;
  bool m_scroll_lane_active = false;
  bool m_scroll_mouse_was_down = false;
  std::weak_ptr<ui_object> m_pending_reveal;

  struct measurement;
  measurement measure_rows(const ui_style& style, bool natural, bool place) const;
  ui_object* active_tab() const;
  void select_tab();
  bool scroll_to(float offset, float maximum);

protected:
  virtual ui_dimension content_area() const;
  bool begin_layout(const ui_style& style, float title_height = 0.f);
  void layout_rows(const std::shared_ptr<ui_style>& style, float title_height, bool natural);
  float rows_height(const ui_style& style) const;
  void think_children(const std::shared_ptr<ui_style>& style);
  void cancel_children();

public:
  ui_parent() = default;
  ui_parent(const ui_parent&) = delete;
  ui_parent& operator=(const ui_parent&) = delete;
  ~ui_parent() override;

  void push(std::shared_ptr<ui_object> object) override;
  virtual void add_child(std::shared_ptr<ui_object> object);
  virtual bool remove(ui_object& child);
  const std::vector<std::shared_ptr<ui_object>>& get_children() const;
  bool get_scroll_enabled();
  void set_scroll_enabled(bool enabled);
  void reveal(ui_object& child);
  void cancel_input() override;
  void input_children(ui_input& input, bool allow_scroll = true);
  void handle_relocations(std::shared_ptr<ui_style> style_ptr, float title_height = 0.f);
  void render_children(std::shared_ptr<ui_draw> draw_ptr, bool draw_scrollbar = true);
  void render_scrollbar(std::shared_ptr<ui_draw> draw_ptr);
  float get_min_width(std::shared_ptr<ui_style> style) override;
};
