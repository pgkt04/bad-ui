#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cassert>
#include "demo.h"
#include "demo_fonts.h"
#include "ui_win_input.h"
#include <cstring>
#include <vector>
#include <d3d9.h>
#include <d3dx9.h>
#pragma comment(lib, "d3d9.lib")
#pragma comment(lib, "d3dx9.lib")

#ifdef _DEBUG
#include <iostream>
#endif

static bool                     g_resize = false;
static LPDIRECT3D9              g_pD3D = NULL;
static LPDIRECT3DDEVICE9        g_pd3dDevice = NULL;
static D3DPRESENT_PARAMETERS    g_d3dpp = {};

LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
bool create_device(HWND window_handle);
void cleanup_device();

struct dx9_face
{
  ID3DXFont* font = nullptr;
  float height;
  std::vector<WCHAR> buffer;

  const WCHAR* utf16(const char* text)
  {
    // UTF-8 byte count (including the terminator) bounds UTF-16 unit count.
    size_t size = std::strlen(text) + 1;
    if (buffer.size() < size)
      buffer.resize(size);
    MultiByteToWideChar(CP_UTF8, 0, text, -1, buffer.data(), static_cast<int>(size));
    return buffer.data();
  }

  dx9_face(ui_font style, LPDIRECT3DDEVICE9 device)
  {
    auto create = [&](const char* family)
    {
      return D3DXCreateFontW(device, -style.m_size, 0, style.m_bold ? FW_BOLD : FW_NORMAL,
        1, style.m_italic, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, utf16(family), &font);
    };
    if (FAILED(create(style.m_family)))
      create("Tahoma");

    TEXTMETRICW metrics = {};
    height = font && font->GetTextMetricsW(&metrics) ? static_cast<float>(metrics.tmHeight) : style.m_size + 2.f;
  }

  ~dx9_face()
  {
    if (font)
      font->Release();
  }

  float measure(const char* text)
  {
    RECT rect = {};
    if (font)
      font->DrawTextW(nullptr, utf16(text), -1, &rect, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX, 0);
    return static_cast<float>(rect.right - rect.left);
  }
};

class ui_dx9_wrapper : public ui_draw
{
  LPDIRECT3DDEVICE9 m_device;
  ID3DXLine* m_line = nullptr;
  IDirect3DStateBlock9* m_texture_state = nullptr;
  bool m_empty_clip = false;
  demo_fonts<dx9_face> m_fonts;

  void release_resources()
  {
    m_fonts.clear();
    if (m_texture_state)
    {
      m_texture_state->Release();
      m_texture_state = nullptr;
    }
    if (m_line)
    {
      m_line->Release();
      m_line = nullptr;
    }
  }

public:
  explicit ui_dx9_wrapper(LPDIRECT3DDEVICE9 device) : m_device(device)
  {
    D3DXCreateLine(m_device, &m_line);
  }

  ~ui_dx9_wrapper() override { release_resources(); }

  bool draw_texture(const void* native, ui_dimension dest, ui_dimension uv) override
  {
    if (!native || dest.m_w <= 0.f || dest.m_h <= 0.f || uv.m_w <= 0.f || uv.m_h <= 0.f)
      return false;
    if (m_empty_clip)
      return true;

    // DrawPrimitiveUP also clears stream 0. Capture all state, including the
    // stream source, and leave the active scissor untouched during the draw.
    HRESULT saved = m_texture_state ? m_texture_state->Capture() :
      m_device->CreateStateBlock(D3DSBT_ALL, &m_texture_state);
    if (FAILED(saved))
      return false;

    auto texture = static_cast<IDirect3DTexture9*>(const_cast<void*>(native));
    struct vertex { float x, y, z, rhw, u, v; };
    const float x = dest.m_x - 0.5f, y = dest.m_y - 0.5f;
    const float u = uv.m_x, v = uv.m_y;
    const vertex quad[] = {
      { x,            y,            0.f, 1.f, u,          v },
      { x + dest.m_w, y,            0.f, 1.f, u + uv.m_w, v },
      { x,            y + dest.m_h, 0.f, 1.f, u,          v + uv.m_h },
      { x + dest.m_w, y + dest.m_h, 0.f, 1.f, u + uv.m_w, v + uv.m_h }
    };

    m_device->SetPixelShader(nullptr);
    m_device->SetVertexShader(nullptr);
    m_device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
    m_device->SetRenderState(D3DRS_ZENABLE, FALSE);
    m_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    m_device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    m_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    m_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    m_device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    m_device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    bool drawn = SUCCEEDED(m_device->SetTexture(0, texture)) &&
      SUCCEEDED(m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(vertex)));
    m_texture_state->Apply();
    return drawn;
  }

  HRESULT reset_device(D3DPRESENT_PARAMETERS& params)
  {
    release_resources();
    HRESULT result = m_device->Reset(&params);
    if (SUCCEEDED(result))
      result = D3DXCreateLine(m_device, &m_line);
    return result;
  }

protected:
  float apply_font(ui_font font) override
  {
    return m_fonts.select(font, m_device);
  }

  virtual void impl_draw_line(float x0, float y0, float x1, float y1, ui_color color) override
  {
    if (!m_line || FAILED(m_line->Begin()))
      return;

    D3DXVECTOR2 line[] = { D3DXVECTOR2(x0, y0), D3DXVECTOR2(x1, y1) };
    m_line->Draw(line, 2, color.get_argb());
    m_line->End();
  }

  virtual void impl_draw_rectangle(ui_dimension dimension, ui_color color) override
  {
    assert(m_device);

    D3DRECT BarRect = { (long)dimension.m_x, (long)dimension.m_y, (long)(dimension.m_x + dimension.m_w), (long)(dimension.m_y + dimension.m_h) };
    m_device->Clear(1, &BarRect, 0x00000001, color.get_argb(), 0, 0);
  }

  virtual void impl_draw_text(const char* text, float x, float y, ui_color color) override
  {
    auto& face = m_fonts.current();
    RECT rect = { (LONG)x, (LONG)y, (LONG)x, (LONG)y };
    if (face.font)
      face.font->DrawTextW(nullptr, face.utf16(text), -1, &rect, DT_SINGLELINE | DT_NOCLIP | DT_NOPREFIX, color.get_argb());
  }

  virtual float impl_measure_text(const char* text) override
  {
    return m_fonts.measure(text);
  }

  // Scissor rect so partially visible text is clipped pixel perfect.
  // Rectangles/lines are pre-clipped by ui_draw (Clear ignores the scissor).
  //
  virtual void apply_clip(const ui_dimension* clip) override
  {
    assert(m_device);

    m_empty_clip = clip && (clip->m_w <= 0.f || clip->m_h <= 0.f);
    if (clip)
    {
      RECT rect = {
        (LONG)clip->m_x,
        (LONG)clip->m_y,
        (LONG)(clip->m_x + clip->m_w),
        (LONG)(clip->m_y + clip->m_h)
      };

      m_device->SetScissorRect(&rect);
      m_device->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
    }
    else
    {
      m_device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    }
  }
};

// Entry point
//
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
#if _DEBUG
  if (AllocConsole())
  {
    FILE* temp;
    freopen_s(&temp, ("CONOUT$"), ("w"), stdout);
    freopen_s(&temp, ("CONOUT$"), ("w"), stderr);
    freopen_s(&temp, ("CONIN$"), ("r"), stdin);
    std::cout.clear();
    std::clog.clear();
    std::cerr.clear();
    std::cin.clear();

    const auto h_con_out = CreateFileA
    (
      ("CONOUT$"),
      GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE,
      NULL,
      OPEN_EXISTING,
      FILE_ATTRIBUTE_NORMAL,
      NULL
    );

    const auto h_con_in = CreateFileA
    (
      ("CONIN$"),
      GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE,
      NULL,
      OPEN_EXISTING,
      FILE_ATTRIBUTE_NORMAL,
      NULL
    );

    SetStdHandle(STD_OUTPUT_HANDLE, h_con_out);
    SetStdHandle(STD_ERROR_HANDLE, h_con_out);
    SetStdHandle(STD_INPUT_HANDLE, h_con_in);
    std::wcout.clear();
    std::wclog.clear();
    std::wcerr.clear();
    std::wcin.clear();
  }
#endif

  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_CLASSDC;
  wc.lpfnWndProc = window_proc;
  wc.hInstance = hInstance;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = L"Bad UI Demo";
  if (!RegisterClassExW(&wc))
    return EXIT_FAILURE;

  demo_init();
  const UINT dpi = GetDpiForSystem();
  RECT frame = { 0, 0, MulDiv(1000, dpi, 96), MulDiv(600, dpi, 96) };
  AdjustWindowRectExForDpi(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
  const auto hwnd = CreateWindowExW(0, wc.lpszClassName, wc.lpszClassName, WS_OVERLAPPEDWINDOW,
    CW_USEDEFAULT, CW_USEDEFAULT, frame.right - frame.left, frame.bottom - frame.top,
    nullptr, nullptr, hInstance, nullptr);
  if (!hwnd)
  {
    demo_shutdown();
    return EXIT_FAILURE;
  }
  ::ShowWindow(hwnd, SW_SHOWDEFAULT);
  ::UpdateWindow(hwnd);

  // Initialise
  if (!create_device(hwnd))
  {
    demo_shutdown();
    cleanup_device();
    return EXIT_FAILURE;
  }

  auto draw_ptr = std::make_shared<ui_dx9_wrapper>(g_pd3dDevice);
  g_resize = false;

  MSG msg = {};
  bool device_lost = false;
  int status = EXIT_SUCCESS;
  while (msg.message != WM_QUIT)
  {
    if (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE))
    {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
      continue;
    }

    RECT client;
    GetClientRect(hwnd, &client);
    if (IsIconic(hwnd) || !client.right || !client.bottom)
    {
      WaitMessage();
      continue;
    }
    if (device_lost || g_resize)
    {
      auto state = g_pd3dDevice->TestCooperativeLevel();
      if (state == D3DERR_DEVICENOTRESET || (g_resize && SUCCEEDED(state)))
      {
        auto params = g_d3dpp;
        params.BackBufferWidth = client.right;
        params.BackBufferHeight = client.bottom;
        state = draw_ptr->reset_device(params);
      }
      if (state == D3DERR_DEVICELOST)
      {
        Sleep(10);
        continue;
      }
      if (FAILED(state))
      {
        status = EXIT_FAILURE;
        break;
      }
      device_lost = false;
      g_resize = false;
    }

    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    const auto clear_color = ui_color(0.26f, 0.27f, 0.32f, 1.00f);

    const auto clear_col_dx = D3DCOLOR_RGBA(
      static_cast<int>(clear_color.m_r * 255.0f),
      static_cast<int>(clear_color.m_g * 255.0f),
      static_cast<int>(clear_color.m_b * 255.0f),
      static_cast<int>(clear_color.m_a * 255.0f)
    );

    g_pd3dDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clear_col_dx, 1.0f, 0);

    if (g_pd3dDevice->BeginScene() >= 0)
    {
      ui_dimension bounds(0.f, 0.f, static_cast<float>(client.right), static_cast<float>(client.bottom));
      demo_frame(draw_ptr, bounds, GetDpiForWindow(hwnd) / 96.f);

      g_pd3dDevice->EndScene();
    }

    const auto result = g_pd3dDevice->Present(
      nullptr,
      nullptr,
      nullptr,
      nullptr
    );

    device_lost = result == D3DERR_DEVICELOST;
  }

  demo_shutdown();
  draw_ptr.reset();
  cleanup_device();
  return status;
}

LRESULT CALLBACK window_proc(const HWND hwnd, const UINT message, const WPARAM wParam, const LPARAM lParam)
{
  if (message == WM_DESTROY)
  {
    PostQuitMessage(0);
    return 0;
  }

  if (message == WM_SIZE)
  {
    g_resize = true;
    return 0;
  }
  if (message == WM_DPICHANGED)
  {
    auto frame = reinterpret_cast<RECT*>(lParam);
    SetWindowPos(hwnd, nullptr, frame->left, frame->top, frame->right - frame->left,
      frame->bottom - frame->top, SWP_NOACTIVATE | SWP_NOZORDER);
    return 0;
  }
  if (message == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT && demo_hide_cursor())
  {
    SetCursor(nullptr);
    return TRUE;
  }

  static win_input::reader input;
  unsigned count = input.get_input(hwnd, message, wParam, lParam);
  for (unsigned i = 0; i < count; ++i)
  {
    input.event.handled = false;
    demo_input(input.event);
  }
  if (count && input.event.handled && message != WM_SYSKEYDOWN)
    return 0;
  return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool create_device(const HWND window_handle)
{
  if ((g_pD3D = Direct3DCreate9(D3D_SDK_VERSION)) == NULL)
    return false;

  // Create the D3DDevice
  ZeroMemory(&g_d3dpp, sizeof(g_d3dpp));
  g_d3dpp.Windowed = TRUE;
  g_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
  g_d3dpp.BackBufferFormat = D3DFMT_UNKNOWN;
  g_d3dpp.EnableAutoDepthStencil = TRUE;
  g_d3dpp.AutoDepthStencilFormat = D3DFMT_D16;
  g_d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;

  if (g_pD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window_handle, D3DCREATE_HARDWARE_VERTEXPROCESSING, &g_d3dpp, &g_pd3dDevice) < 0)
    return false;

  return true;
}

void cleanup_device()
{
  if (g_pd3dDevice)
  {
    g_pd3dDevice->Release();
    g_pd3dDevice = nullptr;
  }
  if (g_pD3D)
  {
    g_pD3D->Release();
    g_pD3D = nullptr;
  }
}

#endif
