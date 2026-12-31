#include "../src/ui_table.h"
#include "../src/ui_tree.h"

#include <cassert>
#include <cstdio>

namespace
{
  class recording_draw : public ui_draw
  {
  public:
    std::vector<std::string> labels;
    std::vector<ui_dimension> rectangles;
    std::vector<ui_dimension> lines;

    void impl_draw_line(float x0, float y0, float x1, float y1, ui_color) override
    {
      lines.emplace_back(x0, y0, x1 - x0, y1 - y0);
    }

    void impl_draw_rectangle(ui_dimension area, ui_color) override
    {
      rectangles.push_back(area);
    }

    void impl_draw_text(const char* text, float, float, ui_color) override
    {
      labels.emplace_back(text);
    }
  };

  bool wheel(ui_object& object, float delta, bool shift = false)
  {
    ui_input event = {};
    event.mouse.pos_x = object.get_dimensions().m_x + 4.f;
    event.mouse.pos_y = object.get_dimensions().m_y + 4.f;
    event.mouse.wheel_delta = delta;
    event.shift = shift;
    object.input(event);
    return event.handled;
  }

  void key(ui_object& object, int key)
  {
    ui_input event = {};
    event.key = key;
    object.input(event);
    assert(event.handled);
  }

  void pointer(ui_object& object, float x, float y, bool down)
  {
    ui_input event = {};
    event.mouse.pos_x = x;
    event.mouse.pos_y = y;
    event.mouse.buttons[ui_button_left] = down;
    object.input(event);
    assert(!down || event.handled);
  }

  void click(ui_object& object, float x, float y)
  {
    pointer(object, x, y, true);
    pointer(object, x, y, false);
  }

  void ranges()
  {
    ui_row_range part(5, 10.f, 20.f, 5.f);
    assert(part.first == 0 && part.last == 3 && part.max_scroll == 30.f);
    assert(part.at(-1.f) == -1 && part.at(0.f) == 0 && part.at(5.f) == 1);
    assert(part.at(19.75f) == 2 && part.at(20.f) == -1);
    assert(part.reveal(0) == 0.f && part.reveal(1) == 5.f && part.reveal(2) == 10.f);
    ui_row_range tail(100000, 20.f, 40.f, 3000000.f);
    assert(tail.first == 99998 && tail.last == 100000 && tail.scroll == 1999960.f);
    ui_row_range empty(0, 20.f, 40.f, 50.f);
    assert(empty.at(0.f) == -1 && empty.scroll == 0.f && empty.first == empty.last);
    ui_row_range hidden(30, 20.f, 0.f, 30.f);
    assert(hidden.first == hidden.last && hidden.at(0.f) == -1);
  }

  void list_edges(const std::shared_ptr<ui_style>& style)
  {
    std::vector<int> rows;
    ui_list list(100000, [&](int source)
    {
      rows.push_back(source);
      return std::to_string(source);
    });
    float h = list.item_height(*style);
    list.set_dimensions({23.f, 17.f, 180.f, h * 3.f});
    list.think(style);
    assert(!wheel(list, h));
    assert(wheel(list, -100001.f * h));
    assert(!wheel(list, -h));
    assert(rows.empty());

    auto draw = std::make_shared<recording_draw>();
    list.render(draw);
    assert((rows == std::vector<int>{99997, 99998, 99999}));
    rows.clear();
    draw->rectangles.clear();
    draw->labels.clear();
    ui_dimension slice(24.f, 18.f + h, 100.f, h - 2.f);
    draw->push_clip(slice);
    list.render(draw);
    assert((rows == std::vector<int>{99998}));
    assert((draw->labels == std::vector<std::string>{"99998"}));
    assert(!draw->rectangles.empty());
    for (const auto& rect : draw->rectangles)
    {
      assert(rect.m_y >= slice.m_y && rect.m_y + rect.m_h <= slice.m_y + slice.m_h);
      assert(rect.m_x >= slice.m_x && rect.m_x + rect.m_w <= slice.m_x + slice.m_w);
    }
    draw->pop_clip();
    ui_dimension clip;
    assert(!draw->get_clip(clip));

    int activated = -1;
    list.on_enter([&] { activated = list.selected_row(); });
    click(list, 42.f, 17.f + h * 1.5f);
    key(list, ui_key_enter);
    assert(activated == 99998);
    key(list, ui_key_home);
    rows.clear();
    list.render(draw);
    assert(list.selected_row() == 0 && (rows == std::vector<int>{0, 1, 2}));
    key(list, ui_key_end);
    key(list, ui_key_page_up);
    assert(list.selected_row() == 99996);
    list.set_row_count(1);
    rows.clear();
    list.render(draw);
    assert(list.selected_row() == -1 && (rows == std::vector<int>{0}));
    assert(!wheel(list, -h));
  }

  void table_order(const std::shared_ptr<ui_style>& style)
  {
    const char* names[] = {"Bee", "Ant", "Bee", "Cub", "Ant"};
    const int sizes[] = {12, 3, 20, 2, 0};
    std::vector<int> columns;
    ui_table table({{"Name", 80.f}, {"Size", 70.f}}, 5, [&](int source, int col) -> std::string
    {
      assert(source >= 0 && source < 5);
      columns.push_back(col);
      return col ? std::to_string(sizes[source]) : std::string(names[source]);
    });
    float h = table.item_height(*style);
    table.set_dimensions({11.f, 9.f, 220.f, 4.f * h});
    table.think(style);
    int changes = 0;
    table.on_change([&] { ++changes; });
    table.select_row(2);
    click(table, 21.f, 10.f);
    assert(table.source_row(0) == 1 && table.source_row(1) == 4);
    assert(table.source_row(2) == 0 && table.source_row(3) == 2);
    assert(table.selected_row() == 2 && changes == 1);
    assert(columns == std::vector<int>(5, 0));
    click(table, 21.f, 10.f);
    assert(table.source_row(0) == 3 && table.source_row(1) == 0 && table.source_row(2) == 2);
    assert(table.selected_row() == 2 && !table.ascending());
    columns.clear();
    table.set_compare([&](int a, int b, int col)
    {
      return col ? sizes[a] < sizes[b] : a < b;
    });
    click(table, 120.f, 10.f);
    assert(columns.empty() && table.sort_column() == 1 && table.ascending());
    assert(table.source_row(0) == 4 && table.source_row(4) == 2 && table.selected_row() == 2);
    key(table, ui_key_up);
    assert(table.selected_row() == 0 && changes == 2);
    click(table, 30.f, 9.f + h * 1.5f);
    assert(table.selected_row() == 1);
    table.sort_by(-1);
    assert(table.source_row(0) == 0 && table.selected_row() == 1);

    pointer(table, 91.f, 10.f, true);
    pointer(table, 121.f, 10.f, true);
    pointer(table, 121.f, 10.f, false);
    assert(table.column_width(0) == 110.f && table.sort_column() == -1);
    pointer(table, 121.f, 10.f, true);
    pointer(table, -100.f, 10.f, true);
    pointer(table, -100.f, 10.f, false);
    assert(table.column_width(0) > 0.f && table.column_width(0) < 110.f);
    assert(table.column_width(1) == 70.f && table.selected_row() == 1);

    table.set_dimensions({11.f, 9.f, 90.f, 4.f * h});
    table.set_column_width(0, 120.f);
    table.set_column_width(1, 120.f);
    table.set_row_count(2);
    auto draw = std::make_shared<recording_draw>();
    table.render(draw);
    assert((columns == std::vector<int>{0, 0}));
    assert(wheel(table, -500.f, true));
    columns.clear();
    table.render(draw);
    assert((columns == std::vector<int>{1, 1}));
    assert(!wheel(table, -500.f, true));
  }

  void hierarchy(const std::shared_ptr<ui_style>& style)
  {
    ui_tree tree;
    float h = tree.item_height(*style);
    tree.set_dimensions({0.f, 0.f, 200.f, h * 3.f});
    tree.think(style);
    int root = tree.add_node("World", -1, true);
    int light = tree.add_node("Light");
    int group = tree.add_node("Characters", root, true);
    int mesh = tree.add_node("Mesh", group);
    int floor = tree.add_node("Floor", root);
    assert(tree.add_node("Invalid", 5) == -1);
    assert(tree.visible_count() == 5 && tree.visible_node(1) == group && tree.visible_node(2) == mesh);
    assert(tree.visible_node(3) == floor && tree.visible_node(4) == light);
    tree.select_node(mesh);
    tree.set_expanded(group, false);
    assert(tree.selected_node() == group && tree.visible_node(2) == floor);
    key(tree, ui_key_left);
    assert(tree.selected_node() == root);
    key(tree, ui_key_left);
    assert(tree.visible_count() == 2 && tree.visible_node(1) == light);
    key(tree, ui_key_right);
    assert(tree.visible_count() == 4 && !tree.expanded(group));
    key(tree, ui_key_right);
    assert(tree.selected_node() == group);
    key(tree, ui_key_right);
    key(tree, ui_key_down);
    assert(tree.selected_node() == mesh);
    click(tree, .5f * h, .5f * h);
    assert(!tree.expanded(root) && tree.selected_node() == root);
    click(tree, 2.f * h, 1.5f * h);
    assert(tree.selected_node() == light);
    tree.select_node(mesh);
    assert(tree.expanded(root) && tree.visible_count() == 5);
    assert(wheel(tree, -10.f * h));
    auto draw = std::make_shared<recording_draw>();
    tree.render(draw);
    assert((draw->labels == std::vector<std::string>{"Mesh", "Floor", "Light"}));
    tree.set_expanded(root, false);
    draw->labels.clear();
    tree.render(draw);
    assert((draw->labels == std::vector<std::string>{"World", "Light"}));
    assert(draw->lines.size() == 2 && draw->lines.front().m_w > 0.f && draw->lines.back().m_w < 0.f);
    tree.clear();
    assert(tree.visible_count() == 0 && tree.selected_node() == -1);

    int parent = -1;
    for (int i = 0; i < 50000; ++i)
      parent = tree.add_node("Node", parent, true);
    assert(tree.visible_count() == 50000);
    tree.select_node(parent);
    tree.set_expanded(0, false);
    assert(tree.visible_count() == 1 && tree.selected_node() == 0);
    tree.select_node(parent);
    assert(tree.visible_count() == 50000 && tree.visible_node(49999) == parent);
  }
}

int main()
{
  auto style = std::make_shared<ui_style>();
  ranges();
  list_edges(style);
  table_order(style);
  hierarchy(style);
  std::puts("PASS: virtual rows, clipped providers, stable sorting, column drags, tree navigation and collapse");
}
