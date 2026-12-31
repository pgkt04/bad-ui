#include "../src/ui_dropdown.h"
#include "../src/ui_form.h"
#include "../src/ui_node.h"
#include "../src/ui_tab.h"
#include "../src/ui_text.h"

#include <cassert>
#include <cstdio>
#include <cstring>

int main()
{
  auto style = std::make_shared<ui_style>();
  style->m_font = {"Arial", 13, true};
  style->m_title_font = {"Georgia", 29};
  style->m_tab_font = {nullptr, 17};
  auto form = std::make_shared<ui_form>(ui_dimension(0, 0, 640, 480), "Settings", 0, false);
  auto tab = std::make_shared<ui_tab>("Video");
  auto other = std::make_shared<ui_tab>("Audio");
  other->set_font_size(26);
  form->push(tab);
  form->push(other);

  auto heading = std::make_shared<ui_text>("Display");
  heading->set_font_size(30);
  const char* options[] = {"Borderless", "Fullscreen"};
  int selected = 0;
  auto mode = std::make_shared<ui_dropdown>("Mode", options, 2, &selected);
  mode->set_value_font({"Courier New", 24});
  tab->push(heading);
  tab->push(mode);
  form->think(style);

  auto caption = heading->get_font(*style);
  assert(caption.m_size == 30 && caption.m_bold && std::strcmp(caption.m_family, "Arial") == 0);
  assert(tab->get_tab_height() == other->get_row_height(*style));
  assert(tab->get_dimensions().m_y >= style->line_height(form->get_font(*style)));
  auto row = heading->get_dimensions();
  auto field = mode->get_dimensions();
  assert(row.m_y >= tab->get_dimensions().m_y + tab->get_tab_height());
  assert(field.m_y == row.m_y + row.m_h + style->m_padding);
  assert(field.m_h == style->line_height(mode->get_value_font(*style)));

  ui_input mouse = {};
  mouse.mouse.pos_x = field.m_x + field.m_w * 0.5f;
  auto click = [&](float y)
  {
    mouse.mouse.pos_y = y;
    mouse.mouse.buttons[ui_button_left] = true;
    mouse.handled = false;
    form->input(mouse);
    mouse.mouse.buttons[ui_button_left] = false;
    mouse.handled = false;
    form->input(mouse);
  };
  click(field.m_y + field.m_h - 1.f);
  click(field.m_y + field.m_h * 3.f - 1.f);
  assert(selected == 1);

  heading->set_font({});
  style->m_font = {"Georgia", 16};
  form->think(style);
  assert(mode->get_dimensions().m_y < field.m_y);
  assert(!heading->get_font(*style).m_bold && heading->get_font(*style).m_size == 16);

  ui_node node("Mix", 10.f, 20.f);
  auto large = std::make_shared<ui_text>("Level", ui_font("Arial", 36));
  auto port_row = std::make_shared<ui_text>("Gain");
  node.push(large);
  node.push(port_row);
  auto port = node.add_output(1);
  node.think(style);
  float x, y;
  node.get_port_pos(port, x, y);
  auto target = port_row->get_dimensions();
  assert(y == target.m_y + target.m_h * 0.5f);
  assert(target.m_y > large->get_dimensions().m_y + large->get_dimensions().m_h);
  std::puts("PASS: font inheritance, title, mixed tab/row sizing, dropdown hit areas and node ports");
}
