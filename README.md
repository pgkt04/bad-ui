# bad-ui

A small retained-mode C++11 UI for game tools. Build the control tree once, send input events to `form->input(input)`, then call `form->think(style)` and `form->render(draw)` each frame. The renderer only needs lines, filled rectangles and text. The samples use Cocoa and Direct3D 9.

## Frame monitor

![Performance tab showing FPS and frame time over the last 240 frames](resources/performance.png)

The demo opens on **Performance**. It records the last 240 intervals between UI frames. The plots show individual frames, newest on the right. The summary reports average FPS (frame count divided by elapsed time), mean and worst frame time, and how many frames exceeded the 60 FPS budget. Uncheck **Record frames** to freeze the history, hover over a plot to inspect a frame, or click **Clear history** to start again.

To measure your game rather than the demo, feed the controls once per game frame on the UI thread:

```cpp
auto stats = std::make_shared<ui_frame_stats>(240, 1000.f / 60.f);
auto fps = std::make_shared<ui_plot>("Frame rate", 240, 116.f, "FPS");
fps->set_reference(60.f);
tab->push(stats);
tab->push(fps);
```

```cpp
if (frame_ms > 0.f) {
  stats->add_frame(frame_ms);
  fps->add_sample(1000.f / frame_ms);
}
```

`ui_plot` accepts any finite scalar, including negative values. Each sample takes one slot, not a fixed amount of time. The oldest sample drops out when the buffer fills. Call `clear()` on both controls to reset the window.

## Fonts

```cpp
style->m_metrics = draw;
style->m_font = {"Arial", 14};
style->m_title_font = {"Arial", 17, true};
style->m_tab_font = {nullptr, 15};
style->m_value_font = {"Courier New", 14};

auto heading = std::make_shared<ui_text>("Audio", ui_font("Georgia", 20, true));
auto slider = std::make_shared<ui_slider>("Volume", &volume);
slider->set_font_size(16);
slider->set_value_font({"Courier New", 18, true});
tab->push(heading);
tab->push(slider);
```

`ui_font` takes a family name, size in UI units, bold and italic. Keep family names and labels alive while the controls use them. A null family inherits the face and its traits. Size zero inherits the size. `set_font()` overrides one caption, `set_font_size()` changes just its size, and `set_font({})` restores the style. Sliders, dropdowns and color pickers also accept `set_value_font()`. Rows grow to fit the taller of the label and value.

For a custom renderer, override `ui_draw::apply_font` to select the face for both drawing and measurement and return its line height. Override `impl_measure_text` for exact widths. Set `style->m_metrics` to the same renderer before layout. Single-font renderers still work without these hooks.

![bad-ui demo](resources/demo.png)

## macOS

Build and run the native Cocoa/CoreGraphics sample host:

```sh
make macos
./build/bad-ui-macos
```

The Visual Studio/D3D9 sample remains available under `src/bad-ui.sln` for Windows.
