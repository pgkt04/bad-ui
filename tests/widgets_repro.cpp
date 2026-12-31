#include "../src/ui_button.h"
#include "../src/ui_checkbox.h"
#include "../src/ui_color_picker.h"
#include "../src/ui_dropdown.h"
#include "../src/ui_form.h"
#include "../src/ui_misc.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

struct frame : ui_draw
{
  struct label { std::string text; float x, y; };
  std::vector<label> labels;
  std::vector<ui_dimension> fills;
  std::vector<ui_dimension> lines;

  void impl_draw_text(const char* text, float x, float y, ui_color) override
  {
    labels.push_back({text, x, y});
  }
  void impl_draw_rectangle(ui_dimension area, ui_color) override { fills.push_back(area); }
  void impl_draw_line(float x, float y, float end_x, float end_y, ui_color) override
  {
    lines.emplace_back(x, y, end_x - x, end_y - y);
  }
  const label* find(const char* text) const
  {
    for (const auto& item : labels)
      if (item.text == text)
        return &item;
    return nullptr;
  }
};

static std::shared_ptr<frame> paint(ui_object& widget)
{
  auto result = std::make_shared<frame>();
  widget.render(result);
  ui_dimension clip;
  assert(!result->get_clip(clip));
  return result;
}

static void place(ui_object& widget, const std::shared_ptr<ui_style>& style)
{
  widget.set_dimensions(ui_dimension(0, 0, 800, widget.get_row_height(*style)));
  widget.think(style);
}

static void key(ui_object& target, int code)
{
  ui_input event = {};
  event.key = code;
  target.input(event);
  assert(event.handled);
}

static bool pointer(ui_object& target, float x, float y, bool down, float wheel = 0.f)
{
  ui_input event = {};
  event.mouse.pos_x = x;
  event.mouse.pos_y = y;
  event.mouse.buttons[ui_button_left] = down;
  event.mouse.wheel_delta = wheel;
  target.input(event);
  return event.handled;
}

static void click(ui_object& target, float x, float y)
{
  auto handled = pointer(target, x, y, true);
  pointer(target, x, y, false);
  assert(handled);
}

static void activation(const std::shared_ptr<ui_style>& style)
{
  int clicks = 0, enters = 0;
  ui_button button("Play", [&] { ++clicks; });
  button.on_enter([&] { ++enters; });
  place(button, style);
  pointer(button, 10, 5, true);
  ui_input text = {};
  text.text = "x";
  button.input(text);
  assert(clicks == 0);
  pointer(button, 10, 5, false);
  assert(clicks == 1 && enters == 1);
  pointer(button, 10, 5, true);
  button.set_enabled(false);
  button.set_enabled(true);
  pointer(button, 10, 5, false);
  text.mouse.buttons[ui_button_left] = true;
  text.mouse.pos_x = 10;
  text.mouse.pos_y = 5;
  button.input(text);
  pointer(button, 10, 5, false);
  assert(clicks == 1);
  key(button, ui_key_enter);
  key(button, ui_key_space);
  assert(clicks == 3 && enters == 3);

  bool enabled = false;
  int changes = 0;
  ui_checkbox checkbox("Bloom", &enabled);
  checkbox.on_change([&] { ++changes; });
  place(checkbox, style);
  pointer(checkbox, 4, 5, true);
  checkbox.set_visible(false);
  checkbox.set_visible(true);
  pointer(checkbox, 4, 5, false);
  pointer(checkbox, 4, 5, true);
  pointer(checkbox, 600, 5, false);
  assert(!enabled && changes == 0);
  key(checkbox, ui_key_space);
  assert(enabled && changes == 1 && !paint(checkbox)->lines.empty());
  click(checkbox, 4, 5);
  assert(!enabled && changes == 2);
}

static void popup_focus(const std::shared_ptr<ui_style>& style)
{
  int actions = 0, selected = 0, changes = 0;
  const char* items[] = {"Low", "Medium", "High"};
  ui_form form(ui_dimension(0, 0, 600, 300), "Graphics", 0, false);
  auto& button = form.add<ui_button>("Apply", [&] { ++actions; });
  auto& choice = form.add<ui_dropdown>("Quality", items, 3, &selected);
  choice.on_change([&] { ++changes; });
  auto& behind = form.add<ui_button>("Behind", [&] { ++actions; });
  form.think(style);
  auto b = button.get_dimensions();
  auto d = choice.get_dimensions();
  auto x = d.m_x + d.m_w * .6f;
  click(form, x, b.m_y + b.m_h * .5f);
  click(form, x, d.m_y + d.m_h * .5f);
  click(form, x, d.m_y + d.m_h * 2.5f);
  assert(selected == 1 && changes == 1 && actions == 1 && choice.get_focused());
  key(form, ui_key_enter);
  key(form, ui_key_end);
  key(form, ui_key_escape);
  assert(selected == 1 && changes == 1 && !choice.get_render_last());
  key(form, ui_key_space);
  key(form, ui_key_down);
  key(form, ui_key_enter);
  assert(selected == 2 && changes == 2);
  key(form, ui_key_down);
  assert(selected == 2 && changes == 2);
  key(form, ui_key_enter);
  behind.focus();
  assert(!choice.get_render_last());

  ui_color color(255, 0, 0, 255);
  ui_color_picker picker("Tint", &color);
  int edits = 0;
  picker.on_change([&] { ++edits; });
  place(picker, style);
  key(picker, ui_key_enter);
  key(picker, ui_key_right);
  assert(edits == 0);
  key(picker, ui_key_space);
  key(picker, ui_key_right);
  key(picker, ui_key_space);
  key(picker, ui_key_down);
  assert(edits == 2 && color.m_g > 0.f && color.m_a == 254.f);
  key(picker, ui_key_escape);
  assert(edits == 3 && color.m_g == 0.f && color.m_a == 255.f && !picker.get_render_last());
  click(picker, 160, 5);
  pointer(picker, 160, 70, true);
  auto green = color.m_g;
  pointer(picker, 160, 70, true);
  assert(edits == 4);
  picker.set_enabled(false);
  picker.set_enabled(true);
  pointer(picker, 130, 100, false);
  assert(!picker.get_render_last() && edits == 4 && green == color.m_g);
}

static void bindings(const std::shared_ptr<ui_style>& style)
{
  int code = 'P', changes = 0;
  bool flag = false;
  ui_form form(ui_dimension(0, 0, 500, 240), "Bindings", 0, false);
  auto& record = form.add<ui_keybind>("Pause", &code);
  auto& other = form.add<ui_checkbox>("Mute", &flag);
  record.on_change([&] { ++changes; });
  form.think(style);
  record.focus();
  key(form, ui_key_enter);
  ui_input committed = {};
  committed.text = "x";
  form.input(committed);
  assert(record.capturing() && code == 'P');
  key(form, ui_key_escape);
  assert(!record.capturing() && code == 'P' && changes == 0);
  key(form, ui_key_enter);
  key(form, ui_key_tab);
  assert(record.get_focused() && !record.capturing() && code == ui_key_tab && changes == 1);
  key(form, ui_key_tab);
  assert(other.get_focused());
  auto d = record.get_dimensions();
  click(form, d.m_x + d.m_w * .5f, d.m_y + d.m_h * .5f);
  key(form, ui_key_f12);
  assert(code == ui_key_f12 && changes == 2 && paint(record)->find("F12"));
  key(form, ui_key_backspace);
  key(form, ui_key_delete);
  assert(!code && changes == 3);
  key(form, ui_key_enter);
  record.set_visible(false);
  assert(!record.capturing() && !form.wants_keyboard());
}

static void progress(const std::shared_ptr<ui_style>& style)
{
  float value = 25.f;
  ui_progress bar("Upload", &value, 100.f);
  place(bar, style);
  auto picture = paint(bar);
  assert(picture->find("Upload") && picture->find("25 / 100"));
  assert(picture->fills.size() == 2 && picture->fills[1].m_w == picture->fills[0].m_w * .25f);
  value = 125.f;
  picture = paint(bar);
  assert(picture->fills.size() == 2 && picture->fills[1].m_w == picture->fills[0].m_w && value == 125.f);
  value = std::numeric_limits<float>::quiet_NaN();
  picture = paint(bar);
  assert(picture->fills.size() == 1 && picture->find("--") && std::isnan(value));
}

static void memory(const std::shared_ptr<ui_style>& style)
{
  unsigned char data[4099] = {};
  data[0] = 'Z';
  data[sizeof(data) - 1] = 0xab;
  float real = 1.5f;
  std::memcpy(data + 1, &real, sizeof(real));
  ui_memory_view view(data, sizeof(data), 2);
  int changes = 0;
  view.on_change([&] { ++changes; });
  place(view, style);
  view.select(1);
  auto picture = paint(view);
  assert(picture->find("0x00000001") && picture->find("5A") && picture->find("Z"));
  assert(picture->labels.back().text.find("i32 1069547520   f32 1.5") != std::string::npos);
  auto hex = picture->find("5A");
  auto ascii = picture->find("Z");
  click(view, hex->x + 1, hex->y + 1);
  assert(view.offset() == 0 && changes == 1);
  key(view, ui_key_right);
  click(view, ascii->x + 1, ascii->y + 1);
  assert(view.offset() == 0 && changes == 3);
  auto top = pointer(view, 20, 20, false, 40.f);
  auto down = pointer(view, 20, 20, false, -40.f);
  picture = paint(view);
  assert(!top && down && !picture->find("Z") && view.offset() == 0 && changes == 3);
  key(view, ui_key_end);
  key(view, ui_key_right);
  assert(view.offset() == sizeof(data) - 1 && changes == 4);
  picture = paint(view);
  assert(picture->find("0x00001002") && picture->find("0x00001000") && picture->find("AB"));
  assert(!picture->find("Z") && picture->find("u8 171   i16 --   i32 --   f32 --"));
  key(view, ui_key_page_up);
  assert(view.offset() < sizeof(data) - 1);
  key(view, ui_key_home);
  assert(view.offset() == 0 && paint(view)->find("Z"));
  view.select((std::numeric_limits<std::size_t>::max)());
  view.set_buffer(data + 1, sizeof(real));
  assert(view.offset() == sizeof(real) - 1);
  view.set_buffer(nullptr, 500);
  assert(view.offset() == 0 && paint(view)->find("No bytes"));
}

int main()
{
  auto style = std::make_shared<ui_style>();
  activation(style);
  popup_focus(style);
  bindings(style);
  progress(style);
  memory(style);
  std::puts("PASS: activation, popup focus, key capture, progress bounds and virtual byte selection");
}
