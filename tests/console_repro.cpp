#include "../src/ui_console.h"
#include "../src/ui_form.h"
#include "../src/ui_inspector.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

class recorded_frame : public ui_draw
{
public:
  std::vector<std::string> text;

  bool contains(const std::string& value) const
  {
    return std::find(text.begin(), text.end(), value) != text.end();
  }

  void impl_draw_text(const char* value, float x, float y, ui_color) override
  {
    assert(std::isfinite(x) && std::isfinite(y));
    text.emplace_back(value);
  }

  void impl_draw_rectangle(ui_dimension area, ui_color) override
  {
    assert(area.m_w > 0.f && area.m_h > 0.f);
  }

  void impl_draw_line(float x0, float y0, float x1, float y1, ui_color) override
  {
    assert(std::isfinite(x0) && std::isfinite(x1) && std::isfinite(y0) && std::isfinite(y1));
  }
};

static void send(ui_form& form, int key, const char* text = "")
{
  ui_input event = {};
  event.key = key;
  event.text = text;
  form.input(event);
  assert(event.handled);
}

static void commands()
{
  std::string result;
  ui_form form({ 0, 0, 520, 310 }, "Console", 0, false);
  auto& console = form.add<ui_console>(210.f, 12);
  auto echo = [&](const std::string& args) { result = args; };
  assert(console.register_command("echo", echo));
  assert(!console.register_command("echo", echo));
  assert(!console.register_command("not a name", echo));
  assert(!console.register_command("none", {}));
  assert(!console.execute("  \t"));
  assert(!console.execute("echo bad\necho more"));
  assert(!console.execute("unregistered echo invalid"));
  assert(result.empty());
  assert(console.filtered_line(console.filtered_count() - 1).level == ui_log_level::error);
  assert(console.execute("  echo\t arg  \"two words\"  "));
  assert(result == "arg  \"two words\"  ");
  assert(console.register_command("showfps", echo));
  assert(console.register_command("showgrid", echo));
  assert(console.register_command(u8"caf\u00e9", echo));
  assert(console.register_command(u8"caf\u00ea", echo));

  form.think(std::make_shared<ui_style>());
  console.focus_prompt();
  send(form, 0, "ca");
  send(form, ui_key_tab);
  assert(console.command_line() == "caf");
  send(form, ui_key_escape);
  send(form, 0, "sh");
  send(form, ui_key_tab);
  assert(console.command_line() == "show");
  send(form, ui_key_tab);
  assert(console.command_line() == "showfps");
  send(form, ui_key_tab);
  assert(console.command_line() == "showgrid");
  send(form, ui_key_escape);
  send(form, 0, "ec");
  send(form, ui_key_tab);
  send(form, 0, "one  two");
  send(form, ui_key_enter);
  assert(result == "one  two" && console.command_line().empty());

  send(form, 0, "draft");
  send(form, ui_key_up);
  assert(console.command_line() == "echo one  two");
  send(form, ui_key_up);
  assert(console.command_line() == "echo  arg  \"two words\"  ");
  send(form, ui_key_down);
  send(form, ui_key_down);
  send(form, 0, "!");
  assert(console.command_line() == "draft!");
  send(form, ui_key_escape);
  send(form, ui_key_tab);
  send(form, 0, "unknown");
  assert(console.search() == "unknown" && console.filtered_count() == 1);
  send(form, ui_key_escape);
  assert(console.search().empty() && console.filtered_count() == console.log_size());

  console.focus_prompt();
  for (int i = 0; i < 130; ++i)
    console.execute("echo " + std::to_string(i));
  for (int i = 0; i < 130; ++i)
    send(form, ui_key_up);
  assert(console.command_line() == "echo 2");
}

static void log_view()
{
  ui_log_view empty(100.f, 0);
  empty.log("discard");
  assert(empty.log_size() == 0);

  ui_log_view log(100.f, 3);
  log.log("Asset A\r\nother\n", ui_log_level::warning);
  log.log("bad asset", ui_log_level::error);
  log.set_search("ASset");
  assert(log.filtered_count() == 2);
  log.set_level_enabled(ui_log_level::warning, false);
  assert(log.filtered_count() == 1 && log.filtered_line(0).text == "bad asset");
  log.log("asset B");
  log.set_level_enabled(ui_log_level::warning, true);
  assert(log.filtered_count() == 2 && log.filtered_line(1).text == "asset B");
  log.log("other");
  log.log("later");
  assert(log.filtered_count() == 1 && log.filtered_line(0).text == "asset B");
  log.clear_log();
  assert(log.filtered_count() == 0 && log.log_size() == 0);

  auto draw = std::make_shared<recorded_frame>();
  ui_log_view stream(120.f, 1000);
  stream.set_dimensions({ 0, 0, 520, 120 });
  stream.think(std::make_shared<ui_style>());
  for (int i = 0; i < 1000; ++i)
    stream.log("row" + std::to_string(i));
  stream.render(draw);
  assert(draw->contains("row999") && !draw->contains("row0"));
  assert(draw->text.size() < 32);

  ui_input wheel = {};
  wheel.mouse.pos_x = 30.f;
  wheel.mouse.pos_y = 70.f;
  wheel.mouse.wheel_delta = 45.f;
  stream.input(wheel);
  assert(wheel.handled && !stream.following_tail());
  draw->text.clear();
  stream.render(draw);
  assert(!draw->contains("row999") && draw->contains("row995"));
  auto paused = draw->text;
  stream.log("row1000");
  draw->text.clear();
  stream.render(draw);
  assert(draw->text == paused);
  stream.set_follow_tail(true);
  draw->text.clear();
  stream.render(draw);
  assert(draw->contains("row1000"));
}

static void properties()
{
  bool enabled = false;
  float mass = 1.f, position[] = { 1.f, 2.f, 3.f };
  int count = 18;
  double timer = 5.5;
  ui_form form({ 0, 0, 560, 410 }, "Properties", 0, false);
  auto& inspector = form.add<ui_inspector>("Entity");
  auto& toggle = inspector.add_property("Enabled", &enabled);
  auto& number = inspector.add_property("Mass", &mass);
  auto& vector = inspector.add_vec3("Position", position);
  auto& watch = form.add<ui_watch>(160.f);
  assert(watch.pin("Enabled", &enabled));
  assert(watch.pin("Mass", &mass));
  assert(watch.pin("Y", position + 1));
  assert(watch.pin("Timer", &timer));
  auto style = std::make_shared<ui_style>();
  form.think(style);

  toggle.focus();
  send(form, ui_key_space);
  assert(enabled && watch.value("Enabled") == "true");
  number.focus();
  send(form, 0, "3.25");
  send(form, ui_key_enter);
  assert(mass == 3.25f && watch.value("Mass") == "3.25");
  vector.focus();
  send(form, ui_key_down);
  send(form, 0, "-8");
  send(form, ui_key_enter);
  assert(position[0] == 1.f && position[2] == 3.f && watch.value("Y") == "-8");
  inspector.set_expanded(false);
  assert(!vector.get_focused());
  form.think(style);

  watch.focus();
  send(form, ui_key_end);
  send(form, ui_key_space);
  assert(!watch.pinned("Timer") && watch.visible_count() == 3);
  send(form, ui_key_right);
  send(form, ui_key_end);
  send(form, ui_key_enter);
  assert(watch.pinned("Timer") && watch.value("Timer") == "5.5");
  assert(watch.pin("Mass", &count));
  assert(watch.visible_count() == 4 && watch.value("Mass") == "18");
  count = -9;
  auto draw = std::make_shared<recorded_frame>();
  watch.render(draw);
  assert(draw->contains("-9") && draw->contains("5.5"));
  timer = (std::numeric_limits<double>::max)();
  watch.render(draw);
  timer = -timer;
  watch.render(draw);
  assert(watch.remove("Mass") && !watch.pin("Mass"));
  assert(watch.value("Mass").empty() && watch.visible_count() == 3);
}

int main()
{
  commands();
  log_view();
  properties();
}
