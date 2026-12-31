#include "../src/ui_form.h"
#include "../src/ui_tab.h"
#include "../src/ui_checkbox.h"
#include "../src/ui_edit.h"
#include "../src/ui_button.h"
#include "../src/ui_canvas.h"
#include "../src/ui_scaled_draw.h"

#include <cassert>
#include <cstdio>

struct surface : ui_draw
{
  ui_dimension painted, stroke;
  ui_color pixel, label;
  void impl_draw_line(float x, float y, float end, float bottom, ui_color) override
  {
    stroke = {x, y, end - x, bottom - y};
  }
  void impl_draw_rectangle(ui_dimension area, ui_color color) override
  {
    painted = area;
    pixel = color;
  }
  void impl_draw_text(const char*, float, float, ui_color color) override { label = color; }
};

static void scaling()
{
  auto native = std::make_shared<surface>();
  auto draw = std::make_shared<ui_scaled_draw>(native, 2.f);
  auto style = std::make_shared<ui_style>();
  style->m_metrics = draw;
  style->m_background = {10, 10, 10, 255};
  style->m_accent = {210, 70, 40, 255};
  style->m_text = {240, 240, 240, 255};
  ui_form panel({0, 0, 320, 200}, "Scale");
  auto& custom = panel.custom(37.f, [](ui_draw& d, ui_dimension area, const ui_style& theme)
  {
    d.draw_rectangle(area, theme.m_accent);
    d.draw_line(area.m_x, area.m_y, area.m_x + 30.f, area.m_y, theme.m_text);
  });
  custom.set_enabled(false);
  panel.text("After");
  panel.think(style);
  panel.render(draw);
  assert(native->painted.m_h == 74.f && native->pixel.m_r == 110.f);
  assert(native->stroke.m_w == 60.f && native->label.m_r == 240.f);
  ui_mouse mouse = {};
  mouse.pos_x = 200.f;
  mouse.pos_y = 64.f;
  auto logical = draw->to_logical(mouse);
  assert(logical.pos_x == 100.f && logical.pos_y == 32.f);
}

static void mouse(ui_form& form, ui_dimension area, bool left = false, bool right = false)
{
  ui_input event = {};
  event.mouse.pos_x = area.m_x + 5.f;
  event.mouse.pos_y = area.m_y + 5.f;
  event.mouse.buttons[ui_button_left] = left;
  event.mouse.buttons[ui_button_right] = right;
  form.input(event);
}

static void key(ui_form& form, int code, bool shift = false)
{
  ui_input event = {};
  event.key = code;
  event.shift = shift;
  form.input(event);
  assert(event.handled);
}

int main()
{
  scaling();
  auto style = std::make_shared<ui_style>();
  int hover_in = 0, hover_out = 0, focus_in = 0, focus_out = 0, fired = 0;
  bool checked = false;
  std::string value;
  ui_form form({0, 0, 600, 360}, "Debug");
  auto& tab = form.tab("Settings");
  auto& field = tab.input_text("Name", &value);
  auto& hidden = tab.checkbox("Hidden", &checked);
  auto& disabled = tab.button("Disabled", [&] { ++fired; });
  auto& action = tab.button("Run", [&] { ++fired; });
  hidden.set_visible(false);
  disabled.set_enabled(false);
  field.on_hover([&](bool in) { in ? ++hover_in : ++hover_out; });
  field.on_focus([&](bool in) { in ? ++focus_in : ++focus_out; });
  field.context_action("Clear", [&] { value.clear(); });
  field.context_action("Reset", [&] { value = "reset"; });
  form.think(style);
  auto area = field.get_dimensions();
  area.m_x += 120.f;
  mouse(form, area);
  mouse(form, area, true);
  mouse(form, area);
  assert(field.get_focused() && form.wants_keyboard() && form.wants_mouse());
  assert(hover_in == 1 && focus_in == 1);
  ui_input event = {};
  event.text = "XYZ";
  form.input(event);
  assert(value == "XYZ");
  key(form, ui_key_tab);
  assert(action.get_focused() && focus_out == 1);
  key(form, ui_key_enter);
  assert(fired == 1);
  key(form, ui_key_tab, true);
  assert(field.get_focused());
  mouse(form, area, false, true);
  mouse(form, area);
  key(form, ui_key_down);
  key(form, ui_key_enter);
  assert(value == "reset" && !form.wants_keyboard());
  mouse(form, disabled.get_dimensions(), true);
  mouse(form, disabled.get_dimensions());
  assert(hover_out == 1 && fired == 1 && !disabled.get_focused());
  field.focus();
  assert(field.get_focused());
  field.set_visible(false);
  assert(!form.wants_keyboard() && focus_in == focus_out);
  field.set_visible(true);
  form.think(style);
  field.focus();
  assert(tab.remove(field));
  assert(!form.wants_keyboard());
  auto& replacement = tab.checkbox("Active", &checked);
  int changes = 0;
  replacement.on_change([&] { ++changes; });
  form.think(style);
  replacement.focus();
  key(form, ui_key_space);
  assert(checked && changes == 1);
  mouse(form, action.get_dimensions(), true);
  mouse(form, {800, 600, 0, 0}, true);
  assert(form.wants_mouse());
  ui_input lost = {};
  lost.focus_lost = true;
  form.input(lost);
  assert(!form.wants_keyboard() && !form.wants_mouse());
  mouse(form, action.get_dimensions());
  assert(fired == 1);

  auto canvas = std::make_shared<ui_canvas>();
  auto source = std::make_shared<ui_node>("A", 0.f, 0.f);
  auto target = std::make_shared<ui_node>("B", 200.f, 0.f);
  source->text("Out");
  target->text("In");
  canvas->push(source);
  canvas->push(target);
  assert(canvas->connect(source.get(), source->add_output(0), target.get(), target->add_input(0)));
  assert(canvas->remove(*source));
  assert(canvas->get_wires().empty() && source->get_parent() == nullptr);
  assert(!canvas->connect(source.get(), 0, target.get(), 0));
  std::puts("PASS: keyboard focus, capture, menus, callbacks, runtime changes and node removal");
}
