#pragma once

#include "ui.h"

#include <memory>

std::shared_ptr<ui_style> demo_create_style();
std::shared_ptr<ui_form> demo_create_ui();

void demo_init();
void demo_shutdown();
void demo_input(ui_input& input);
void demo_frame(std::shared_ptr<ui_draw> draw, ui_dimension bounds, float scale = 1.f);
bool demo_hide_cursor();
bool demo_wants_mouse();
bool demo_wants_keyboard();
