#ifdef _WIN32

#include "ui_win_input.h"

static void modifiers(ui_input& input)
{
  const bool control = GetKeyState(VK_CONTROL) < 0;
  // AltGr synthesizes Ctrl+Alt, but is a text modifier, not a shortcut.
  const bool alt_gr = control && GetKeyState(VK_RMENU) < 0;
  input.shift = GetKeyState(VK_SHIFT) < 0;
  input.ctrl = control && !alt_gr;
  input.alt = GetKeyState(VK_MENU) < 0 && !alt_gr;
  input.keymap.keys[ui_key_shift].down = input.shift;
  input.keymap.keys[ui_key_ctrl].down = input.ctrl;
  input.keymap.keys[ui_key_alt].down = input.alt;
}

static bool dragging(const ui_mouse& mouse)
{
  return mouse.buttons[ui_button_left] || mouse.buttons[ui_button_middle] || mouse.buttons[ui_button_right];
}

unsigned win_input::reader::get_input(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
  event.key = ui_key_none;
  event.text.clear();
  event.focus_lost = false;
  event.mouse.wheel_delta = 0.f;

  switch (message)
  {
  case WM_CAPTURECHANGED:
  case WM_CANCELMODE:
  case WM_KILLFOCUS:
    if (message != WM_KILLFOCUS && !dragging(event.mouse))
      return 0;
    m_high_surrogate = 0;
    event = ui_input{};
    if (GetCapture() == window)
      ReleaseCapture();
    event.focus_lost = true;
    return 1;

  case WM_KEYDOWN:
  case WM_SYSKEYDOWN:
  case WM_KEYUP:
  case WM_SYSKEYUP:
  {
    if (wParam >= 256 || wParam == VK_PROCESSKEY || wParam == VK_PACKET)
      return 0;
    int key = static_cast<int>(wParam);
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)
      key = '0' + key - VK_NUMPAD0;
    bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
    event.keymap.keys[key].down = down;
    modifiers(event);
    if (!down)
      return 0;
    event.key = key;
    return LOWORD(lParam);
  }

  case WM_CHAR:
  {
    modifiers(event);
    WCHAR unit = static_cast<WCHAR>(wParam);
    WCHAR high = m_high_surrogate;
    m_high_surrogate = 0;
    if (event.ctrl || event.alt || unit < 0x20 || (unit >= 0x7f && unit < 0xa0))
      return 0;
    if (IS_HIGH_SURROGATE(unit))
    {
      m_high_surrogate = unit;
      return 0;
    }
    WCHAR pair[] = { high, unit };
    bool paired = high && IS_LOW_SURROGATE(unit);
    char bytes[4];
    int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, paired ? pair : &unit,
      paired ? 2 : 1, bytes, sizeof(bytes), nullptr, nullptr);
    if (!size)
      return 0;
    event.text.assign(bytes, size);
    return LOWORD(lParam);
  }

  case WM_MOUSEMOVE:
  case WM_MOUSEWHEEL:
  case WM_LBUTTONDOWN:
  case WM_LBUTTONUP:
  case WM_MBUTTONDOWN:
  case WM_MBUTTONUP:
  case WM_RBUTTONDOWN:
  case WM_RBUTTONUP:
    break;
  default:
    return 0;
  }

  POINT point = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
  if (message == WM_MOUSEWHEEL)
  {
    ScreenToClient(window, &point);
    event.mouse.wheel_delta = GET_WHEEL_DELTA_WPARAM(wParam) * (40.f / WHEEL_DELTA);
  }
  else if (message != WM_MOUSEMOVE)
  {
    auto button = message == WM_LBUTTONDOWN || message == WM_LBUTTONUP ? ui_button_left :
      message == WM_MBUTTONDOWN || message == WM_MBUTTONUP ? ui_button_middle : ui_button_right;
    bool down = message == WM_LBUTTONDOWN || message == WM_MBUTTONDOWN || message == WM_RBUTTONDOWN;
    event.mouse.buttons[button] = down;
    if (down && GetCapture() != window)
      SetCapture(window);
    else if (!dragging(event.mouse) && GetCapture() == window)
      ReleaseCapture();
  }
  event.mouse.pos_x = static_cast<float>(point.x);
  event.mouse.pos_y = static_cast<float>(point.y);
  modifiers(event);
  return 1;
}

#endif
