#include "../src/ui_button.h"
#include "../src/ui_form.h"
#include "../src/ui_group.h"
#include "../src/ui_section.h"
#include "../src/ui_tab.h"
#include "../src/ui_table.h"
#include "../src/ui_text.h"

#include <cassert>

static void click(ui_object& root, ui_dimension area)
{
  ui_input event = {};
  event.mouse.pos_x = area.m_x + area.m_w * .5f;
  event.mouse.pos_y = area.m_y + area.m_h * .5f;
  event.mouse.buttons[ui_button_left] = true;
  root.input(event);
  event.handled = false;
  event.mouse.buttons[ui_button_left] = false;
  root.input(event);
}

class measured_text : public ui_text
{
public:
  mutable int measures = 0;
  int frames = 0;
  explicit measured_text(const char* text) : ui_text(text) {}

  float get_row_height(const ui_style& style) const override
  {
    ++measures;
    return ui_text::get_row_height(style);
  }

  bool think(std::shared_ptr<ui_style> style) override
  {
    ++frames;
    return ui_text::think(style);
  }
};

static void inline_layout()
{
  auto style = std::make_shared<ui_style>();
  ui_column column(true);
  column.set_dimensions({10, 20, 340, 200});
  auto& left = column.add<measured_text>("Name");
  left.set_width(68.f);
  left.set_alignment(ui_align::right);
  auto& right = column.text("Value", {nullptr, 26});
  right.set_inline();
  right.set_auto_width();
  right.set_spacing(7.f);
  auto& below = column.text("Next");
  below.set_spacing(12.f);
  column.think(style);
  auto a = left.get_dimensions();
  auto b = right.get_dimensions();
  assert(a.m_y == b.m_y && a.m_w == 68.f);
  assert(b.m_x == a.m_x + a.m_w + 7.f && b.m_w == right.get_min_width(style));
  assert(b.m_x + b.m_w == 349.f);
  assert(below.get_dimensions().m_y == b.m_y + b.m_h + 12.f);
  auto measures = left.measures;
  column.think(style);
  assert(left.measures == measures && left.frames == 2);

  right.set_visible(false);
  column.think(style);
  assert(left.get_dimensions().m_x + a.m_w == 349.f);
  assert(below.get_dimensions().m_y == a.m_y + a.m_h + 12.f);
  style->m_font.m_size = 32;
  column.think(style);
  assert(left.get_dimensions().m_h > a.m_h);
  assert(below.get_dimensions().m_y == a.m_y + left.get_dimensions().m_h + 12.f);
  left.set_alignment(ui_align::center);
  column.set_dimensions({20, 30, 400, 200});
  column.think(style);
  assert(left.get_dimensions().m_x == 21.f + style->m_padding + (398.f - style->m_padding - a.m_w) * .5f);
  right.set_visible(true);
  right.set_auto_width(false);
  left.set_width(0.f);
  column.think(style);
  assert(left.get_dimensions().m_w == right.get_dimensions().m_w);
  assert(right.get_dimensions().m_x + right.get_dimensions().m_w == 419.f);
}

static void live_groups()
{
  auto style = std::make_shared<ui_style>();
  auto survivor = std::make_shared<ui_text>("Persistent");
  {
    ui_group group(true);
    group.set_dimensions({0, 0, 450, 200});
    group.push(survivor);
    group.think(style);
    auto first = survivor->get_dimensions();
    group.split();
    auto& second = group.text("Right");
    group.think(style);
    assert(survivor->get_dimensions().m_w < first.m_w);
    assert(second.get_dimensions().m_x > survivor->get_dimensions().m_x);
    assert(group.remove(*survivor));
    assert(!survivor->get_parent() && !group.remove(*survivor));
    group.add_child(survivor);
    group.think(style);
    assert(survivor->get_parent() == second.get_parent());
    assert(survivor->get_dimensions().m_y > second.get_dimensions().m_y);

    int activations = 0;
    ui_button* self = nullptr;
    std::weak_ptr<ui_button> retained;
    auto button = std::make_shared<ui_button>("Delete", [&] {
      assert(group.remove(*self));
      assert(!retained.expired() && !self->get_parent());
      group.text("Replaced");
    });
    button->on_enter([&] { ++activations; });
    self = button.get();
    retained = button;
    group.push(std::move(button));
    group.think(style);
    auto area = self->get_dimensions();
    group.set_enabled(false);
    click(group, area);
    assert(!retained.expired() && activations == 0);
    group.set_enabled(true);
    click(group, area);
    assert(retained.expired() && activations == 1);
  }
  assert(!survivor->get_parent());
}

static void replace_during_dispatch()
{
  auto style = std::make_shared<ui_style>();
  ui_column column(true);
  column.set_dimensions({0, 0, 300, 160});
  auto paint = [](ui_draw& draw, ui_dimension area, const ui_style& style) {
    draw.draw_rectangle(area, style.m_foreground);
  };
  int presses = 0;
  ui_custom* row = nullptr;
  row = &column.custom(25.f, paint, [&](ui_input& event, ui_dimension area) {
    if (!event.mouse.buttons[ui_button_left] || !(UI_IN_AREA(event.mouse, area)))
      return;
    assert(column.remove(*row));
    column.custom(25.f, paint, [&](ui_input& event, ui_dimension) {
      if (event.mouse.buttons[ui_button_left])
        ++presses;
    });
  });
  column.think(style);
  auto area = row->get_dimensions();
  click(column, area);
  assert(presses == 0);
  column.think(style);
  click(column, area);
  assert(presses == 1);
}

static void tabs_and_sections()
{
  auto style = std::make_shared<ui_style>();
  ui_form form({0, 0, 360, 260}, "Layout", 0, false);
  auto& first = form.tab("First");
  auto& second = form.tab("Second");
  auto& wide = second.add<measured_text>("Wide");
  wide.set_width(500.f);
  auto& section = first.group("Transform");
  int activations = 0;
  auto& edit = section.button("Edit", [&] { ++activations; });
  auto& next = first.text("After");
  auto& close = form.text("Close");
  form.think(style);
  auto expanded = next.get_dimensions().m_y;
  auto tab = first.get_dimensions();
  assert(first.children_active() && !second.children_active() && !wide.frames);
  assert(first.hit_area().m_h < tab.m_h && form.get_min_width(style) < 500.f);
  assert(tab.m_y + tab.m_h + style->m_padding == close.get_dimensions().m_y);
  assert(close.get_dimensions().m_y + close.get_dimensions().m_h <= form.get_dimensions().m_h);
  edit.focus();
  assert(edit.get_focused());
  auto last_area = edit.get_dimensions();
  section.set_expanded(false);
  form.think(style);
  assert(!edit.get_focused() && !section.children_active());
  assert(next.get_dimensions().m_y == expanded - last_area.m_h - style->m_padding);
  click(form, last_area);
  assert(!activations);
  click(form, section.hit_area());
  form.think(style);
  assert(section.get_expanded() && next.get_dimensions().m_y == expanded);
  click(form, edit.get_dimensions());
  assert(edit.get_focused() && activations == 1);

  second.set_selected(true);
  assert(form.get_min_width(style) >= 500.f);
  form.think(style);
  assert(!edit.get_focused() && !first.children_active() && wide.frames == 1);
  second.set_visible(false);
  form.think(style);
  assert(first.get_selected() && !second.get_selected() && wide.frames == 1);
  assert(first.hit_area().m_w == form.get_dimensions().m_w);
}

static void nested_scroll()
{
  auto style = std::make_shared<ui_style>();
  ui_column column(true);
  column.set_dimensions({0, 0, 240, 86});
  auto& list = column.add<ui_list>(20, [](int row) { return std::to_string(row); }, 46.f);
  auto& section = column.group("More");
  section.text("Details");
  auto& last = section.text("End");
  column.think(style);
  auto original = list.get_dimensions();
  ui_input wheel = {};
  wheel.mouse.pos_x = original.m_x + 10.f;
  wheel.mouse.pos_y = original.m_y + 12.f;
  wheel.mouse.wheel_delta = -10000.f;
  column.input(wheel);
  column.think(style);
  assert(wheel.handled && list.get_dimensions().m_y == original.m_y);
  wheel.handled = false;
  wheel.mouse.wheel_delta = -8.f;
  column.input(wheel);
  column.think(style);
  assert(wheel.handled && list.get_dimensions().m_y == original.m_y - 8.f);
  column.reveal(last);
  column.think(style);
  auto bottom = last.get_dimensions();
  assert(bottom.m_y + bottom.m_h <= 85.f && bottom.m_y >= 1.f);
  section.set_visible(false);
  column.think(style);
  assert(list.get_dimensions().m_y == original.m_y && list.get_dimensions().m_w > original.m_w);
}

int main()
{
  inline_layout();
  live_groups();
  replace_during_dispatch();
  tabs_and_sections();
  nested_scroll();
}
