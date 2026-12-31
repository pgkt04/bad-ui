#include "../src/ui_workspace.h"
#include "../src/ui_button.h"
#include "../src/ui_canvas.h"
#include "../src/ui_dropdown.h"
#include "../src/ui_section.h"
#include <algorithm>
#include <cassert>
#include <sstream>

struct frame : ui_draw
{
  std::vector<std::string> labels;
  std::vector<ui_dimension> boxes, lines;

  void impl_draw_text(const char* text, float, float, ui_color) override { labels.emplace_back(text); }
  void impl_draw_rectangle(ui_dimension r, ui_color) override { boxes.push_back(r); }
  void impl_draw_line(float x, float y, float x1, float y1, ui_color) override
  {
    lines.emplace_back(x, y, x1 - x, y1 - y);
  }
  bool shown(const char* text) const
  {
    return std::find(labels.begin(), labels.end(), text) != labels.end();
  }
};

struct scene
{
  ui_workspace ws;
  std::shared_ptr<ui_style> style = std::make_shared<ui_style>();
  ui_dimension bounds = {20, 30, 800, 500};

  scene()
  {
    style->m_window_min_dynamic = false;
    style->m_window_min_height = 40.f;
    style->m_window_resize_enabled = true;
    style->m_accent = {200, 60, 40, 255};
  }

  std::shared_ptr<ui_form> add(const char* id, ui_dimension rect)
  {
    auto form = std::make_shared<ui_form>(rect, id, 0, false);
    assert(ws.add(id, form));
    return form;
  }

  void layout() { ws.think(style, bounds); }

  bool point(float x, float y, bool down)
  {
    ui_input event = {};
    event.mouse.pos_x = x;
    event.mouse.pos_y = y;
    event.mouse.buttons[ui_button_left] = down;
    ws.input(event);
    return event.handled;
  }

  void click(float x, float y)
  {
    assert(point(x, y, true));
    assert(point(x, y, false));
  }

  std::shared_ptr<frame> paint()
  {
    auto result = std::make_shared<frame>();
    ws.render(result);
    return result;
  }
};

static void routing()
{
  int a = 0, b = 0;
  scene s;
  auto back = s.add("Back", {50, 80, 300, 170});
  auto front = s.add("Front", {175, 80, 300, 170});
  auto& left = back->button("Left", [&] { ++a; });
  auto& right = front->button("Right", [&] { ++b; });
  assert(!s.ws.add("Again", front));
  assert(!s.ws.add("Back", std::make_shared<ui_form>(s.bounds, "Other", 0, false)));
  s.layout();
  auto row = right.get_dimensions();
  auto y = row.m_y + row.m_h * 0.5f;
  s.click(220, y);
  assert(a == 0 && b == 1 && right.get_focused() && s.ws.wants_keyboard());
  s.point(90, y, false);
  assert(left.get_hovered() && !right.get_hovered() && right.get_focused());
  ui_input key = {};
  key.key = ui_key_enter;
  s.ws.input(key);
  assert(key.handled && b == 2 && a == 0);

  s.click(90, y);
  s.click(220, y);
  assert(a == 2 && b == 2 && left.get_focused() && !right.get_focused());
  assert(s.point(400, y, true));
  assert(s.point(700, y, true) && s.ws.wants_mouse());
  assert(s.point(90, y, false));
  assert(a == 2 && b == 2);
  assert(!s.point(700, y, true));
  assert(!s.ws.wants_keyboard() && !s.ws.wants_mouse());
  assert(!s.point(90, y, true) && !s.ws.wants_mouse());
  assert(!s.point(90, y, false));
  assert(a == 2);

  s.point(400, y, true);
  ui_input lost = {};
  lost.focus_lost = true;
  s.ws.input(lost);
  assert(!s.ws.wants_mouse() && !s.ws.wants_keyboard());
  s.point(400, y, false);
  assert(b == 2);
  s.point(220, y, true);
  assert(s.ws.remove("Front") && !s.ws.wants_keyboard() && !s.ws.wants_mouse());
  s.point(220, y, false);
  assert(a == 2 && b == 2);
  s.click(220, y);
  assert(a == 3);
}

static void title_close()
{
  scene s;
  auto tools = s.add("Tools", {80, 100, 300, 180});
  auto& button = tools->button("Action", [] {});
  s.layout();
  s.click(370, 108);
  assert(tools->get_visible());
  tools->set_closable(true);
  s.layout();
  button.focus();
  assert(s.ws.wants_keyboard());
  s.point(370, 108, true);
  s.point(240, 160, true);
  s.point(240, 160, false);
  assert(tools->get_visible() && tools->get_dimensions().m_x == 80 && tools->get_dimensions().m_y == 100);
  assert(!s.ws.wants_keyboard());
  s.point(370, 108, true);
  assert(tools->get_visible());
  s.point(370, 108, false);
  assert(!tools->get_visible() && !s.ws.wants_mouse() && !s.paint()->shown("Tools"));
  tools->set_visible(true);
  assert(s.ws.dock("Tools", ui_dock::left));
  s.layout();
  s.click(418, 38);
  assert(!tools->get_visible());
  tools->set_visible(true);
  s.layout();
  assert(s.ws.docked("Tools") == ui_dock::left && s.paint()->shown("Action"));
  s.point(100, 38, true);
  s.point(350, 150, true);
  s.point(350, 150, false);
  assert(tools->get_visible() && s.ws.docked("Tools") == ui_dock::floating);
}

static void overflow_popup()
{
  int selected = 0;
  const char* modes[] = {"One", "Two", "Three", "Four"};
  scene s;
  s.add("Under", {80, 65, 300, 180});
  auto owner = s.add("Over", {80, 65, 300, 60});
  auto& popup = owner->dropdown("Mode", modes, 4, &selected);
  s.layout();
  auto row = popup.get_dimensions();
  s.click(260, row.m_y + row.m_h * 0.5f);
  auto y = row.m_y + row.m_h * 4.5f;
  assert(y > owner->get_dimensions().m_y + owner->get_dimensions().m_h);
  s.click(260, y);
  assert(selected == 3);
}

static void docking()
{
  scene s;
  auto a = s.add("A", {80, 100, 260, 180});
  s.layout();
  s.point(130, 108, true);
  s.point(21, 250, true);
  s.layout();
  assert(s.ws.docked("A") == ui_dock::floating);
  auto preview = s.paint();
  assert(std::any_of(preview->boxes.begin(), preview->boxes.end(), [](ui_dimension r)
  {
    return r.m_x == 20 && r.m_y == 30 && r.m_w == 400 && r.m_h == 500;
  }));
  s.point(21, 250, false);
  s.layout();
  assert(s.ws.docked("A") == ui_dock::left && a->get_dimensions().m_w == 400);
  s.point(418, 150, true);
  s.point(318, 150, true);
  s.point(318, 150, false);
  s.bounds.m_w = 640;
  s.layout();
  assert(a->get_dimensions().m_w == 240);
  s.click(120, 38);
  assert(s.ws.docked("A") == ui_dock::left);
  s.point(120, 38, true);
  s.point(350, 160, true);
  s.point(350, 160, false);
  s.layout();
  auto floating = a->get_dimensions();
  assert(s.ws.docked("A") == ui_dock::floating && floating.m_w == 260 && floating.m_h == 180);
  assert(floating.m_x < 350 && 350 < floating.m_x + floating.m_w && floating.m_y == 152);

  auto b = s.add("B", {200, 100, 250, 140});
  s.bounds.m_w = 800;
  assert(s.ws.dock("A", ui_dock::left) && s.ws.dock("B", ui_dock::right));
  s.layout();
  s.point(418, 210, true);
  s.point(318, 210, false);
  assert(a->get_dimensions().m_w == 300 && b->get_dimensions().m_w == 500);
  auto c = s.add("C", {100, 100, 300, 90});
  auto d = s.add("D", {100, 100, 300, 90});
  assert(s.ws.dock("C", ui_dock::top, 0.25f));
  assert(s.ws.dock("D", ui_dock::left, 0.375f));
  s.layout();
  auto first = a->get_dimensions();
  assert(first.m_y == 155 && first.m_y + first.m_h == d->get_dimensions().m_y);
  assert(c->get_dimensions().m_h == 125 && b->get_dimensions().m_h == 375);
  s.ws.raise("A");
  d->set_visible(false);
  s.layout();
  assert(a->get_dimensions().m_h == 375);
  assert(s.ws.dock("A", ui_dock::floating));
  assert(a->get_dimensions().m_x == floating.m_x && a->get_dimensions().m_y == floating.m_y);
}

static std::string snapshot(const ui_workspace& ws)
{
  std::ostringstream out;
  assert(ws.save(out));
  return out.str();
}

static void persistence()
{
  scene s;
  auto a = s.add("Panel A", {70.5f, 65, 285.25f, 140});
  auto b = s.add("Panel B", {120, 95, 300, 200});
  auto graph = s.add("Graph", {100, 40, 300, 180});
  auto& outer = a->group("Rendering", false);
  auto& inner = outer.group("Post FX", true);
  auto node = std::make_shared<ui_node>("Math", 10, 20);
  auto& nested = node->group("Node settings", false);
  graph->add<ui_canvas>().push(node);
  graph->set_visible(false);
  s.layout();
  assert(s.ws.dock("Panel A", ui_dock::right, 0.375f));
  assert(s.ws.raise("Panel A"));
  auto saved = snapshot(s.ws);

  assert(s.ws.dock("Panel A", ui_dock::floating));
  a->set_dimensions({300, 300, 420, 220});
  assert(s.ws.remove("Panel B") && s.ws.add("Panel B", b));
  outer.set_expanded(true);
  inner.set_expanded(false);
  nested.set_expanded(true);
  graph->set_visible(true);
  auto changed = snapshot(s.ws);
  auto reject = [&](const std::string& corrupt)
  {
    std::istringstream in(corrupt);
    assert(!s.ws.load(in));
    assert(snapshot(s.ws) == changed);
  };
  reject(saved.substr(0, saved.size() - 2));
  reject(saved + "garbage");
  auto repeated = saved;
  repeated.replace(repeated.find("Panel A"), 7, "Panel B");
  reject(repeated);
  auto negative = saved;
  negative.replace(negative.find("285.25"), 6, "-1");
  reject(negative);
  auto wrong_section = saved;
  wrong_section.replace(wrong_section.find("Post FX"), 7, "Rendering");
  reject(wrong_section);

  std::istringstream in(saved);
  assert(s.ws.load(in));
  s.layout();
  assert(!outer.get_expanded() && inner.get_expanded() && !nested.get_expanded());
  assert(!graph->get_visible() && s.ws.docked("Panel A") == ui_dock::right);
  assert(a->get_dimensions().m_x == 520 && a->get_dimensions().m_w == 300);
  auto painted = s.paint();
  assert(painted->labels.front() == "Panel B" && !painted->shown("Graph"));
  assert(snapshot(s.ws) == saved);
  assert(s.ws.dock("Panel A", ui_dock::floating));
  assert(a->get_dimensions().m_x == 70.5f && a->get_dimensions().m_w == 285.25f);
  a->group("Rendering");
  std::ostringstream duplicate;
  assert(!s.ws.save(duplicate) && duplicate.str().empty());
}

static void overlay()
{
  scene s;
  s.layout();
  s.ws.hud.metric("FPS", "60");
  s.ws.hud.metric("FPS", "61");
  s.ws.hud.toast("Saved", 1.f);
  s.ws.hud.toast("Connected", 2.f);
  s.point(780, 45, false);
  assert(!s.ws.wants_mouse() && !s.ws.wants_keyboard());
  s.ws.hud.tick(1.f);
  auto painted = s.paint();
  assert(!painted->shown("Saved") && painted->shown("Connected"));
  assert(painted->shown("FPS") && painted->shown("61") && !painted->shown("60"));
  s.ws.hud.tick(1.f);
  s.ws.hud.clear_metrics();
  assert(s.paint()->labels.empty());
}

int main()
{
  routing();
  title_close();
  overflow_popup();
  docking();
  persistence();
  overlay();
}
