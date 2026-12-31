#pragma once

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ui_defs.h"
#include <Windows.h>

namespace win_input
{
  class reader
  {
    WCHAR m_high_surrogate = 0;

  public:
    ui_input event = {};

    // One reader per window. Zero means no event; Win32 can coalesce repeats.
    unsigned get_input(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
  };
}

#endif
