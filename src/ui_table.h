#pragma once

#include "ui_control.h"

// [first, last) includes partially visible rows. All distances are logical pixels.
class ui_row_range
{
  int m_count;
  float m_row, m_height;

public:
  int first = 0, last = 0;
  float scroll = 0.f, max_scroll = 0.f;

  ui_row_range(int count, float row_height, float viewport_height, float scroll_y);
  int at(float local_y) const;
  float reveal(int row) const;
};

class ui_row_view : public ui_control
{
  struct geometry;
  float m_height;
  bool m_header;
  bool m_reveal = false;
  float m_scroll[2] = {};
  int m_drag_axis = -1;
  float m_grab = 0.f;
  ui_mouse m_mouse = {};

  geometry arrange(const ui_style& style);

protected:
  float m_content_width = 0.f;

  ui_row_view(float height, bool header);
  void reveal_selection() { m_reveal = true; }
  void reset_scroll();
  virtual int current_index() const = 0;
  virtual void select_index(int index) = 0;
  // Index -1 is the header. The area includes the scroll offset.
  virtual void press(int index, ui_dimension area, const ui_mouse& mouse) = 0;
  virtual void draw_row(ui_draw& draw, const ui_style& style, ui_dimension area, int index) const = 0;

public:
  virtual int visible_count() const = 0;
  float item_height(const ui_style& style) const;
  float get_row_height(const ui_style& style) const override;
  float get_min_width(std::shared_ptr<ui_style> style) override;
  bool think(std::shared_ptr<ui_style> style) override;
  void cancel_input() override;
  void input(ui_input& input) override;
  void render(std::shared_ptr<ui_draw> draw) override;
};

struct ui_table_column
{
  std::string title;
  float width;
};

class ui_table : public ui_row_view
{
public:
  using cell_fn = std::function<std::string(int source, int column)>;
  using compare_fn = std::function<bool(int source_a, int source_b, int column)>;

  ui_table(std::vector<ui_table_column> columns, int rows, cell_fn text, float height = 180.f);
  void set_row_count(int rows);
  int visible_count() const override { return m_count; }
  int source_row(int display) const;
  int selected_row() const { return source_row(m_current); }
  void select_row(int source);

  // The comparator orders ascending. Without one a sort fetches one text key per row.
  void set_compare(compare_fn less);
  void sort_by(int column, bool ascending = true);
  int sort_column() const { return m_sort; }
  bool ascending() const { return m_ascending; }
  float column_width(int column) const;
  void set_column_width(int column, float width);
  void cancel_input() override;
  void input(ui_input& input) override;

private:
  std::vector<ui_table_column> m_columns;
  int m_count;
  cell_fn m_text;
  compare_fn m_less;
  std::vector<int> m_order;
  int m_current = -1;
  int m_sort = -1;
  bool m_ascending = true;
  int m_resize = -1;
  float m_resize_origin = 0.f;

  void rebuild_order(int selected);
  int current_index() const override { return m_current; }
  void select_index(int index) override;
  void press(int index, ui_dimension area, const ui_mouse& mouse) override;
  void draw_row(ui_draw& draw, const ui_style& style, ui_dimension area, int index) const override;
};

class ui_list : public ui_table
{
public:
  ui_list(int rows, std::function<std::string(int source)> text, float height = 180.f);
};
