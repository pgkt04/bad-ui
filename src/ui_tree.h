#pragma once

#include "ui_table.h"

class ui_tree : public ui_row_view
{
  struct node
  {
    std::string label;
    int parent, depth;
    bool expanded;
    int first = -1, last = -1, next = -1;
    mutable int row = -1;

    node(std::string text, int parent, int depth, bool expanded);
  };

  std::vector<node> m_nodes;
  int m_last_root = -1;
  int m_selected = -1;
  mutable bool m_dirty = false;
  mutable std::vector<int> m_visible;

  void flatten() const;
  int current_index() const override;
  void select_index(int index) override;
  void press(int index, ui_dimension area, const ui_mouse& mouse) override;
  void draw_row(ui_draw& draw, const ui_style& style, ui_dimension area, int index) const override;

public:
  explicit ui_tree(float height = 180.f);
  // Parents must already exist. IDs remain valid until clear().
  int add_node(std::string label, int parent = -1, bool expanded = false);
  void clear();
  int visible_count() const override;
  int visible_node(int index) const;
  void set_expanded(int id, bool expanded);
  bool expanded(int id) const;
  int selected_node() const { return m_selected; }
  void select_node(int id);
  void input(ui_input& input) override;
};
