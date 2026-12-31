#include "../src/ui_edit.h"
#include "../src/ui_form.h"
#include "../src/ui_slider.h"

#include <cassert>
#include <cfloat>
#include <climits>
#include <cmath>

static void key(ui_object& target, int code, bool shift = false, bool ctrl = false)
{
  ui_input event = {};
  event.key = code;
  event.shift = shift;
  event.ctrl = ctrl;
  target.input(event);
  assert(event.handled);
}

static void type(ui_object& target, const std::string& text)
{
  ui_input event = {};
  event.text = text;
  target.input(event);
  assert(event.handled);
}

static bool mouse(ui_object& target, float x, bool down)
{
  ui_input event = {};
  event.mouse.pos_x = x;
  event.mouse.pos_y = 10.f;
  event.mouse.buttons[ui_button_left] = down;
  target.input(event);
  return event.handled;
}

static void text_input(const std::shared_ptr<ui_style>& style)
{
  std::string text = "abc";
  int changes = 0, commits = 0;
  ui_form form({0, 0, 500, 300}, "Text");
  auto field = std::make_shared<ui_text_input>("Name", &text);
  field->on_change([&] { ++changes; });
  field->on_enter([&] { ++commits; });
  form.push(field);
  form.think(style);
  field->focus();
  key(form, 'A', false, true);
  const std::string pair = "\xc3\xa9\xf0\x90\x8d\x88";
  type(form, pair + "\xe6\xb0\xb4");
  key(form, ui_key_left, true);
  key(form, ui_key_delete);
  assert(text == pair && changes == 2);
  key(form, ui_key_home);
  key(form, ui_key_right);
  key(form, ui_key_delete);
  assert(text == "\xc3\xa9");
  key(form, ui_key_enter);
  assert(commits == 1 && field->get_focused());
  key(form, ui_key_end);
  key(form, ui_key_backspace);
  assert(text.empty());
  key(form, ui_key_escape);
  assert(text == "\xc3\xa9" && changes == 5 && commits == 1);

  field->set_text(pair);
  field->focus();
  key(form, 'A', false, true);
  for (auto bad : {"\xc0\x80", "\xe0\x80\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xe2\x82", "a\nb", "\xe2\x80\xa8"})
    type(form, bad);
  type(form, std::string("a\0b", 3));
  assert(text == pair && changes == 5);
  type(form, "other");
  assert(text == "other");
  key(form, ui_key_escape);
  assert(text == pair);

  std::string selected = "one" + pair + "two";
  ui_text_input standalone("", &selected);
  standalone.set_dimensions({0, 0, 300, 20});
  standalone.think(style);
  auto font = standalone.get_value_font(*style);
  auto left = style->m_padding + style->measure_text("one", font);
  auto right = left + style->measure_text(pair.c_str(), font);
  mouse(standalone, right, true);
  mouse(standalone, left, true);
  mouse(standalone, left, false);
  type(standalone, "-");
  assert(selected == "one-two");
}

static void numbers(const std::shared_ptr<ui_style>& style)
{
  int number = 12, changes = 0, commits = 0;
  float real = 0.25f;
  ui_form form({0, 0, 500, 300}, "Numbers");
  auto integer = std::make_shared<ui_input_int>("Count", &number);
  auto scalar = std::make_shared<ui_input_float>("Value", &real);
  integer->on_change([&] { ++changes; });
  integer->on_enter([&] { ++commits; });
  form.push(integer);
  form.push(scalar);
  form.think(style);
  integer->focus();
  type(form, "2147483647");
  assert(number == 12);
  key(form, ui_key_enter);
  assert(number == INT_MAX && changes == 1 && commits == 1);
  for (auto bad : {"-2147483649", "2147483648", "1.0", "1e2", "0x10", "123x", "--1", "+", " 5"})
  {
    type(form, bad);
    key(form, ui_key_enter);
    assert(number == INT_MAX && changes == 1 && commits == 1);
  }
  type(form, "-2147483648");
  scalar->focus();
  assert(number == INT_MIN && changes == 2 && commits == 1);
  for (auto bad : {"inf", "NaN", "1e+", "0x1p3", "1e999", "-1e-999", "1.25x", "1.2.3"})
  {
    type(form, bad);
    key(form, ui_key_enter);
    assert(real == 0.25f);
  }
  type(form, "-.125e1");
  key(form, ui_key_enter);
  assert(real == -1.25f);
  type(form, "5");
  key(form, ui_key_escape);
  assert(real == -1.25f);
  type(form, "1.00000012");
  key(form, ui_key_enter);
  assert(real == std::nextafter(1.f, 2.f));
  type(form, "not a number");
  scalar->blur();
  assert(real == std::nextafter(1.f, 2.f));
}

static void drags(const std::shared_ptr<ui_style>& style)
{
  float values[] = {1.f, 2.f, 3.f, 4.f};
  ui_vec4 vector("", values, 0.25f);
  vector.set_dimensions({0, 0, 405, 20});
  vector.think(style);
  mouse(vector, 250.f, true);
  mouse(vector, 250.f, false);
  type(vector, "-2.5");
  key(vector, ui_key_down);
  type(vector, "12");
  key(vector, ui_key_escape);
  mouse(vector, 150.f, true);
  mouse(vector, 170.f, true);
  mouse(vector, 180.f, true);
  mouse(vector, 180.f, false);
  assert(values[0] == 1.f && values[1] == 9.5f && values[2] == -2.5f && values[3] == 4.f);

  int count = INT_MAX - 10, changes = 0;
  ui_drag_int drag("", &count, 0.5f);
  drag.on_change([&] { ++changes; });
  drag.set_dimensions({0, 0, 105, 20});
  drag.think(style);
  mouse(drag, 40.f, true);
  mouse(drag, 48.f, true);
  mouse(drag, 48.f, false);
  assert(count == INT_MAX - 6 && changes == 1);
  mouse(drag, 40.f, true);
  mouse(drag, 400.f, true);
  assert(count == INT_MAX - 6 && changes == 1);
  mouse(drag, 32.f, true);
  assert(count == INT_MAX - 10);
  key(drag, ui_key_escape);
  mouse(drag, 32.f, false);
  assert(count == INT_MAX - 6 && changes == 3);

  float large = 42.f;
  ui_drag_float overflow("", &large, FLT_MAX);
  overflow.set_dimensions({0, 0, 105, 20});
  overflow.think(style);
  mouse(overflow, 40.f, true);
  mouse(overflow, 80.f, true);
  mouse(overflow, 80.f, false);
  assert(large == 42.f);
}

static void sliders(const std::shared_ptr<ui_style>& style)
{
  auto row = ui_dimension(0, 0, 100.f + style->m_padding, 20);
  float fraction = 0.f;
  int changes = 0;
  ui_slider normalized("", &fraction, false);
  normalized.set_dimensions(row);
  normalized.think(style);
  normalized.on_change([&] { ++changes; });
  mouse(normalized, 25.f, true);
  assert(fraction == 0.25f);
  mouse(normalized, 125.f, true);
  mouse(normalized, 125.f, false);
  key(normalized, ui_key_right);
  assert(fraction == 1.f && changes == 2);
  key(normalized, ui_key_home);
  key(normalized, ui_key_right);
  assert(fraction == 0.01f);

  ui_slider reversed("", &fraction, 5.f, -5.f, false);
  reversed.set_dimensions(row);
  reversed.think(style);
  mouse(reversed, 75.f, true);
  mouse(reversed, 75.f, false);
  assert(fraction == 2.5f);
  ui_slider fixed("", &fraction, -3.f, -3.f);
  fixed.think(style);
  key(fixed, ui_key_end);
  key(fixed, ui_key_right);
  assert(fraction == -3.f);

  int count = 0;
  ui_slider full("", &count, INT_MIN, INT_MAX);
  full.think(style);
  key(full, ui_key_end);
  key(full, ui_key_left);
  assert(count == INT_MAX - 1);
  key(full, ui_key_home);
  key(full, ui_key_right);
  assert(count == INT_MIN + 1);
  ui_slider narrow("", &count, INT_MAX - 8, INT_MAX, false);
  narrow.set_dimensions(row);
  narrow.think(style);
  mouse(narrow, 50.f, true);
  mouse(narrow, 50.f, false);
  assert(count == INT_MAX - 4);
}

int main()
{
  auto style = std::make_shared<ui_style>();
  text_input(style);
  numbers(style);
  drags(style);
  sliders(style);
}
