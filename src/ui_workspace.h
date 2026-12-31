#pragma once

#include "ui_form.h"
#include <array>
#include <iosfwd>
#include <list>
#include <string>
#include <utility>
#include <vector>

enum class ui_dock { left, right, top, bottom, floating };

class ui_hud
{
  struct message
  {
    std::string text;
    float remaining;
  };
  std::vector<std::pair<std::string, std::string>> m_metrics;
  std::vector<message> m_messages;

public:
  void metric(const char* label, const char* value);
  void clear_metrics() { m_metrics.clear(); }
  void toast(const char* text, float seconds = 3.f);
  void tick(float seconds);
  void render(ui_draw& draw, const ui_style& style, ui_dimension bounds) const;
};

class ui_workspace
{
  struct panel
  {
    std::string id;
    std::shared_ptr<ui_form> form;
    ui_dimension floating;
    ui_dock edge;
  };
  enum class drag { none, title, move, resize };

  // Stable IDs determine placement within an edge; raising only changes paint order.
  std::list<panel> m_panels;
  std::vector<panel*> m_stack;
  std::array<float, 4> m_split = {{0.5f, 0.5f, 0.5f, 0.5f}};
  std::shared_ptr<ui_style> m_style;
  ui_dimension m_bounds;
  ui_mouse m_mouse = {};
  bool m_has_pointer = false;
  panel* m_hover = nullptr;
  panel* m_capture = nullptr;
  drag m_drag = drag::none;
  ui_dimension m_origin;
  float m_press_x = 0.f, m_press_y = 0.f;
  float m_other_split = 0.f;
  ui_dock m_preview = ui_dock::floating;

  panel* find(const std::string& id) const;
  panel* hit() const;
  panel* keyboard_target(bool tab) const;
  void activate(panel* target);
  void leave();
  void release();
  void set_edge(panel& item, ui_dock edge);
  ui_dimension layout_docks(ui_dock preview = ui_dock::floating);
  void begin_drag(panel& item);
  void update_drag();

public:
  ui_hud hud;

  ui_workspace() = default;
  ui_workspace(const ui_workspace&) = delete;
  ui_workspace& operator=(const ui_workspace&) = delete;
  ~ui_workspace();

  bool add(const std::string& id, std::shared_ptr<ui_form> form);
  bool remove(const std::string& id);
  bool raise(const std::string& id);
  // Forms on the same edge share its fraction of the viewport (0.1 to 0.9).
  bool dock(const std::string& id, ui_dock edge, float fraction = 0.5f);
  ui_dock docked(const std::string& id) const;
  void input(ui_input& input);
  void think(std::shared_ptr<ui_style> style, ui_dimension bounds);
  void render(std::shared_ptr<ui_draw> draw);
  bool wants_mouse() const;
  bool wants_keyboard() const;

  // Snapshots require the same form IDs and unique section IDs within each form.
  bool save(std::ostream& output) const;
  bool load(std::istream& input);
};
