#include "demo.h"

#include <chrono>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>

class demo_performance_tab : public ui_tab
{
  using clock = std::chrono::steady_clock;
  clock::time_point m_previous;
  bool m_recording = true;
  bool m_has_previous = false;
  std::shared_ptr<ui_frame_stats> m_stats;
  std::shared_ptr<ui_plot> m_fps;
  std::shared_ptr<ui_plot> m_time;

public:
  demo_performance_tab() : ui_tab("Performance")
  {
    const auto frames = 240;
    const auto target = 60.f;
    m_stats = std::make_shared<ui_frame_stats>(frames, 1000.f / target);
    m_fps = std::make_shared<ui_plot>("Frame rate", frames, 116.f, "FPS");
    m_time = std::make_shared<ui_plot>("Frame time", frames, 116.f, "ms");
    m_fps->set_reference(target);
    m_time->set_reference(1000.f / target);
    push(m_stats);
    push(m_fps);
    push(m_time);
    push(std::make_shared<ui_checkbox>("Record frames", &m_recording));
    push(std::make_shared<ui_text>("Last 240 frames, newest on the right. Pause recording and hover to inspect a frame."));
    push(std::make_shared<ui_button>("Clear history", [this]
    {
      m_stats->clear();
      m_fps->clear();
      m_time->clear();
      m_has_previous = false;
    }));
  }

  float fps() const { return m_stats->fps(); }

  bool think(std::shared_ptr<ui_style> style) override
  {
    if (m_recording)
    {
      auto now = clock::now();
      if (m_has_previous)
      {
        auto ms = std::chrono::duration<float, std::milli>(now - m_previous).count();
        if (ms > 0.f)
        {
          m_stats->add_frame(ms);
          m_fps->add_sample(1000.f / ms);
          m_time->add_sample(ms);
        }
      }
      m_previous = now;
    }
    m_has_previous = m_recording;
    return ui_tab::think(style);
  }
};

std::shared_ptr<ui_style> demo_create_style()
{
  auto style = std::make_shared<ui_style>();
  style->m_accent = ui_color(224, 82, 74, 255);
  style->m_background = ui_color(28, 28, 30, 255);
  style->m_foreground = ui_color(46, 46, 50, 255);
  style->m_text = ui_color(224, 224, 228, 255);
  style->m_font = {"Arial", 14};
  style->m_title_font = {"Arial", 17, true};
  style->m_tab_font = {"Arial", 14, true};
  style->m_value_font = {"Courier New", 14, true};
  style->m_border = ui_color(168, 56, 50, 255);
  style->m_control_height = 20.f;
  style->m_window_title_height = 26.f;
  style->m_padding = 6.f;
  style->m_window_rounding_enabled = false;
  style->m_window_rounding = 0.08f;
  style->m_window_resize_enabled = true;
  style->m_hide_os_cursor = true;
  style->m_group_rounding_enabled = false;
  style->m_group_rounding = 0.025f;
  return style;
}

static std::shared_ptr<ui_form> build_form(const std::shared_ptr<demo_performance_tab>& performance)
{
  static bool notifications = true;
  static bool compact_mode = false;
  static bool sync_enabled = true;
  static bool scroll_items[18] = {};
  static float volume = 0.5f;
  static float brightness = 0.75f;
  static float nested_value = 0.25f;
  static const char* mode_items[] = { "Browse", "Edit", "Review" };
  static const char* quality_items[] = { "Low", "Medium", "High" };
  static int mode = 0;
  static int quality = 2;
  static ui_color demo_color = ui_color(255, 132, 92, 255);
  static bool grid_a = true;
  static bool grid_b = false;
  static bool grid_c = true;
  static float grid_weight_a = 0.4f;
  static float grid_weight_b = 0.6f;
  static float grid_weight_c = 0.3f;
  static float node_src_a[3] = { 0.9f, 0.15f, 0.1f };
  static float node_src_b[3] = { 0.2f, 0.85f, 0.2f };
  static float node_combine[3] = { 0.f, 0.f, 0.f };
  static ui_color node_src_a_color;
  static ui_color node_src_b_color;
  static ui_color node_combine_color;

  const ui_font heading("Georgia", 19, true);
  auto form = std::make_shared<ui_form>(ui_dimension(30, 30, 840, 460), "Bad UI Demo", 0, false);
  {
    form->push(performance);
    auto controls_tab = std::make_shared<ui_tab>("Controls");
    {
      auto controls_group = std::make_shared<ui_group>(false);
      {
        auto basic_group = std::make_shared<ui_group>(true);
        {
          basic_group->push(std::make_shared<ui_text>("Basic controls", heading));
          basic_group->push(std::make_shared<ui_checkbox>("Notifications", &notifications));
          basic_group->push(std::make_shared<ui_checkbox>("Compact mode", &compact_mode));
          basic_group->push(std::make_shared<ui_separator>("Levels"));
          auto volume_slider = std::make_shared<ui_slider>("Volume", &volume);
          volume_slider->set_value_font({"Courier New", 17, true});
          basic_group->push(volume_slider);
          basic_group->push(std::make_shared<ui_slider>("Brightness", &brightness));
          basic_group->push(std::make_shared<ui_separator>());
          basic_group->push(std::make_shared<ui_dropdown>("Mode", mode_items, 3, &mode));
          basic_group->push(std::make_shared<ui_dropdown>("Quality", quality_items, 3, &quality));
          basic_group->push(std::make_shared<ui_button>("Toggle Notifications", [] { notifications = !notifications; }));
        }
        controls_group->push(basic_group);

        controls_group->split();
        auto color_group = std::make_shared<ui_group>(true);
        {
          color_group->push(std::make_shared<ui_text>("Color and actions", heading));
          color_group->push(std::make_shared<ui_color_picker>("Accent Color", &demo_color));
          color_group->push(std::make_shared<ui_button>("Reset Color", [] { demo_color = ui_color(255, 132, 92, 255); }));
          color_group->push(std::make_shared<ui_checkbox>("Preview enabled", &notifications));
        }
        controls_group->push(color_group);

        auto scroll_group = std::make_shared<ui_group>(true);
        {
          scroll_group->push(std::make_shared<ui_text>("Scrollable demo", heading));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 01", &scroll_items[0]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 02", &scroll_items[1]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 03", &scroll_items[2]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 04", &scroll_items[3]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 05", &scroll_items[4]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 06", &scroll_items[5]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 07", &scroll_items[6]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 08", &scroll_items[7]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 09", &scroll_items[8]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 10", &scroll_items[9]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 11", &scroll_items[10]));
          scroll_group->push(std::make_shared<ui_checkbox>("List item 12", &scroll_items[11]));
        }
        controls_group->push(scroll_group);
      }
      controls_tab->push(controls_group);
    }
    form->push(controls_tab);

    auto layout_tab = std::make_shared<ui_tab>("Layout");
    {
      auto layout_group = std::make_shared<ui_group>(true);
      {
        layout_group->push(std::make_shared<ui_text>("Column one"));
        layout_group->push(std::make_shared<ui_checkbox>("Sync enabled", &sync_enabled));
        layout_group->push(std::make_shared<ui_slider>("Nested value", &nested_value));

        auto nested_tab1 = std::make_shared<ui_tab>("Details");
        {
          nested_tab1->push(std::make_shared<ui_text>("Nested tabs stay in flow"));
          nested_tab1->push(std::make_shared<ui_checkbox>("Use cached data", &compact_mode));
          nested_tab1->push(std::make_shared<ui_button>("Flip Sync", [] { sync_enabled = !sync_enabled; }));
        }
        layout_group->push(nested_tab1);

        auto nested_tab2 = std::make_shared<ui_tab>("Status");
        {
          nested_tab2->push(std::make_shared<ui_text>("Secondary nested panel"));
          nested_tab2->push(std::make_shared<ui_checkbox>("Show hints", &notifications));
        }
        layout_group->push(nested_tab2);

        layout_group->split();
        layout_group->push(std::make_shared<ui_text>("Third column"));
        layout_group->push(std::make_shared<ui_checkbox>("Pinned panel", &notifications));
        layout_group->push(std::make_shared<ui_checkbox>("Rounded window", &compact_mode));
        layout_group->push(std::make_shared<ui_button>("Enable Sync", [] { sync_enabled = true; }));
      }
      layout_tab->push(layout_group);
    }
    form->push(layout_tab);

    auto grid_tab = std::make_shared<ui_tab>("Grid");
    {
      // Three separate visible groups laid out side by side by an invisible
      // wrapper (two splits). Use it to confirm the outer margins and every
      // gutter are one padding, exactly like the two-column tabs.
      auto grid_group = std::make_shared<ui_group>(false);
      {
        auto grid_group_a = std::make_shared<ui_group>(true);
        {
          grid_group_a->push(std::make_shared<ui_text>("Column A"));
          grid_group_a->push(std::make_shared<ui_checkbox>("Enable A", &grid_a));
          grid_group_a->push(std::make_shared<ui_slider>("Weight A", &grid_weight_a));
          grid_group_a->push(std::make_shared<ui_dropdown>("Mode", mode_items, 3, &mode));
        }
        grid_group->push(grid_group_a);

        grid_group->split();
        auto grid_group_b = std::make_shared<ui_group>(true);
        {
          grid_group_b->push(std::make_shared<ui_text>("Column B"));
          grid_group_b->push(std::make_shared<ui_checkbox>("Enable B", &grid_b));
          grid_group_b->push(std::make_shared<ui_slider>("Weight B", &grid_weight_b));
          grid_group_b->push(std::make_shared<ui_button>("Reset B", [] { grid_weight_b = 0.5f; }));
        }
        grid_group->push(grid_group_b);

        grid_group->split();
        auto grid_group_c = std::make_shared<ui_group>(true);
        {
          grid_group_c->push(std::make_shared<ui_text>("Column C"));
          grid_group_c->push(std::make_shared<ui_checkbox>("Enable C", &grid_c));
          grid_group_c->push(std::make_shared<ui_slider>("Weight C", &grid_weight_c));
          grid_group_c->push(std::make_shared<ui_dropdown>("Quality", quality_items, 3, &quality));
        }
        grid_group->push(grid_group_c);

        grid_group->split();
        auto grid_group_d = std::make_shared<ui_group>(true);
        {
            grid_group_d->push(std::make_shared<ui_text>("Column C"));
            grid_group_d->push(std::make_shared<ui_checkbox>("Enable C", &grid_c));
            grid_group_d->push(std::make_shared<ui_slider>("Weight C", &grid_weight_c));
            grid_group_d->push(std::make_shared<ui_dropdown>("Quality", quality_items, 3, &quality));
        }
        grid_group->push(grid_group_d);

      }
      grid_tab->push(grid_group);
    }
    form->push(grid_tab);

    auto nodes_tab = std::make_shared<ui_tab>("Nodes");
    {
      auto canvas = std::make_shared<ui_canvas>();

      auto make_color_node = [](const char* title, float x, float y, float* rgb, ui_color* color)
      {
        auto node = std::make_shared<ui_node>(title, x, y);
        node->push(std::make_shared<ui_swatch>(color));
        node->push(std::make_shared<ui_slider>("R", &rgb[0]));
        node->push(std::make_shared<ui_slider>("G", &rgb[1]));
        node->push(std::make_shared<ui_slider>("B", &rgb[2]));
        return node;
      };

      auto source_a = make_color_node("Source A", 40, 30, node_src_a, &node_src_a_color);
      auto source_b = make_color_node("Source B", 40, 190, node_src_b, &node_src_b_color);
      auto combine = make_color_node("Combine", 380, 100, node_combine, &node_combine_color);

      auto out_a = source_a->add_output(0);
      source_b->add_output(0);
      auto in_r = combine->add_input(1);
      combine->add_input(2);
      combine->add_input(3);

      canvas->push(source_a);
      canvas->push(source_b);
      canvas->push(combine);
      canvas->connect(source_a.get(), out_a, combine.get(), in_r);

      // Graph evaluation: source swatches follow their sliders; a wire into
      // Combine's R/G/B input (port rows 1..3) copies that channel from the
      // connected source.
      //
      auto src_a = source_a.get();
      auto src_b = source_b.get();
      auto canvas_ptr = canvas.get();

      canvas->set_on_think([src_a, src_b, canvas_ptr]
      {
        node_src_a_color = ui_color(node_src_a[0] * 255.f, node_src_a[1] * 255.f, node_src_a[2] * 255.f, 255.f);
        node_src_b_color = ui_color(node_src_b[0] * 255.f, node_src_b[1] * 255.f, node_src_b[2] * 255.f, 255.f);

        for (auto& wire : canvas_ptr->get_wires())
        {
          auto channel = wire.m_to->get_port(wire.m_in_port).m_row - 1;

          if (channel < 0 || channel > 2)
            continue;

          auto source = wire.m_from == src_a ? node_src_a : wire.m_from == src_b ? node_src_b : nullptr;

          if (source)
            node_combine[channel] = source[channel];
        }

        node_combine_color = ui_color(node_combine[0] * 255.f, node_combine[1] * 255.f, node_combine[2] * 255.f, 255.f);
      });

      nodes_tab->push(canvas);
    }
    form->push(nodes_tab);

    auto colors_tab = std::make_shared<ui_tab>("Colors");
    {
      auto title = std::make_shared<ui_text>("Shared color state");
      title->set_font_size(22);
      colors_tab->push(title);
      colors_tab->push(std::make_shared<ui_color_picker>("Accent Color", &demo_color));
      colors_tab->push(std::make_shared<ui_checkbox>("Preview enabled", &notifications));
    }
    form->push(colors_tab);
  }

  return form;
}

std::shared_ptr<ui_form> demo_create_ui()
{
  return build_form(std::make_shared<demo_performance_tab>());
}

namespace
{
class demo_session
{
  using clock = std::chrono::steady_clock;
  std::shared_ptr<ui_style> style = demo_create_style();
  std::shared_ptr<demo_performance_tab> performance = std::make_shared<demo_performance_tab>();
  std::shared_ptr<ui_form> main = build_form(performance);
  std::shared_ptr<ui_form> tools = std::make_shared<ui_form>(ui_dimension(150, 80, 740, 428), "Developer tools");
  std::shared_ptr<ui_draw> native;
  std::shared_ptr<ui_scaled_draw> scaled;
  ui_tab& settings = main->tab("Tools");
  ui_console& console = tools->tab("Console").add<ui_console>(304.f);
  ui_tab& profile = tools->tab("Profile");
  ui_profiler& timeline = profile.add<ui_profiler>(130.f);
  ui_histogram& distribution = profile.add<ui_histogram>(240, 20, 40.f, 120.f);
  ui_tab& scene = tools->tab("Scene");
  ui_tab& objects = tools->tab("Table");
  ui_tab& preview = tools->tab("Texture");
  ui_texture_view& texture = preview.add<ui_texture_view>(260.f);
  ui_tab& memory = tools->tab("Memory");
  ui_watch& watch = tools->tab("Watch").add<ui_watch>(295.f);
  clock::time_point last;
  float fps = 0.f, frame_ms = 0.f;
  float speed = 4.f, position[3] = {0.f, 0.f, 1.f};
  int health = 75, copies = 1, shortcut = ui_key_f1 + 1;
  bool enabled = true, hud = false, depth_view = false;
  std::string name = "Player";
  int scale_index = 1;
  ui_keybind* binding = nullptr;
  float mass = 1.f;
  static const int image_size = 64;
  std::array<unsigned char, image_size * image_size * 4> pixels;
  std::array<float, image_size * image_size> depth;

  void toggle_tools()
  {
    tools->set_visible(!tools->get_visible());
    if (tools->get_visible())
      workspace.raise("tools");
  }

  void reset_player()
  {
    speed = 4.f;
    position[0] = position[1] = 0.f;
    position[2] = 1.f;
    health = 75;
    workspace.hud.toast("Player reset");
  }

  void add_settings()
  {
    auto& panel = settings.group();
    auto& player = panel.add<ui_inspector>("Player");
    player.input_text("Name", &name).on_enter([this] { console.log("Player: " + name); });
    auto& active = player.add_property("Enabled", &enabled);
    auto& move = player.add_property("Speed", &speed, -10.f, 10.f);
    move.set_tooltip("Movement speed. Right-click to reset or pin.");
    move.context_action("Reset speed", [this] { speed = 4.f; });
    move.context_action("Pin speed", [this] { watch.pin("Speed", &speed); workspace.hud.toast("Speed pinned"); });
    player.add_vec3("Position", position);
    player.add_property("Health", &health, 0, 100);
    player.drag_int("Copies", &copies);
    player.drag_float("Mass", &mass, 0.01f);
    auto& exact = player.input_float("Exact speed", &speed);
    exact.on_change([this] { speed = std::fmax(-10.f, std::fmin(10.f, speed)); });
    active.on_change([this, &move, &exact] { move.set_enabled(enabled); exact.set_enabled(enabled); });
    player.input_int("Exact copies", &copies);
    player.progress("Speed", &speed, 10.f);
    panel.button("Reset player", [this] { reset_player(); });
    panel.split();
    panel.button("Toggle developer tools", [this] { toggle_tools(); });
    binding = &panel.keybind("Shortcut", &shortcut);
    panel.checkbox("Show FPS overlay", &hud);
    static const char* scales[] = {"80%", "100%", "125%", "150%"};
    panel.dropdown("UI scale", scales, 4, &scale_index);
    panel.separator("Workspace");
    panel.text("Drag a title bar to a screen edge to dock.");
    auto& save = panel.button("Save layout", [this]
    {
      std::ofstream file("bad-ui.layout");
      bool ok = workspace.save(file) && file.flush();
      workspace.hud.toast(ok ? "Saved bad-ui.layout" : "Could not save layout");
    });
    save.set_width(150.f);
    auto& load = panel.button("Load layout", [this]
    {
      std::ifstream file("bad-ui.layout");
      workspace.hud.toast(workspace.load(file) ? "Layout restored" : "No valid bad-ui.layout");
    });
    load.set_inline();
    panel.button("Show notification", [this] { workspace.hud.toast("Notifications are on"); });
    panel.custom(34.f, [this](ui_draw& draw, ui_dimension area, const ui_style& theme)
    {
      auto y = area.m_y + area.m_h * 0.5f;
      draw.draw_line(area.m_x, y, area.m_x + area.m_w, y, theme.m_foreground);
      draw.draw_circle(area.m_x + (speed + 10.f) * area.m_w / 20.f, y, 5.f, theme.m_accent);
    });
  }

  void add_console()
  {
    console.log("Commands: help, echo, clear, hud, reset, fps");
    console.log("Tab completes a command. Up and Down recall previous commands.");
    console.register_command("help", [this](const std::string&) { console.log("help  echo  clear  hud  reset  fps"); });
    console.register_command("echo", [this](const std::string& args) { console.log(args); });
    console.register_command("clear", [this](const std::string&) { console.clear_log(); });
    console.register_command("hud", [this](const std::string&) { hud = !hud; console.log(hud ? "HUD on" : "HUD off"); });
    console.register_command("reset", [this](const std::string&) { reset_player(); console.log("Player reset"); });
    console.register_command("fps", [this](const std::string&) { console.log(std::to_string(fps) + " FPS"); });
  }

  void add_views()
  {
    auto& tree = scene.add<ui_tree>(185.f);
    auto root = tree.add_node("Scene", -1, true);
    auto actor = tree.add_node("Player", root, true);
    tree.add_node("Transform", actor);
    tree.add_node("Camera", actor);
    tree.add_node("Environment", root);
    scene.add<ui_list>(100000, [](int index) { return "Entity " + std::to_string(index); }, 120.f);

    std::vector<ui_table_column> columns = {{"Entity", 220.f}, {"Grid X", 140.f}, {"Grid Y", 140.f}, {"Chunk", 140.f}};
    auto field = [](int id, int column)
    {
      return column == 0 ? id : column == 1 ? id % 500 : column == 2 ? id / 500 : id / 256;
    };
    auto& table = objects.add<ui_table>(std::move(columns), 100000, [field](int id, int column)
    {
      return (column == 0 ? "Entity " : "") + std::to_string(field(id, column));
    }, 284.f);
    table.set_compare([field](int a, int b, int column) { return field(a, column) < field(b, column); });
    table.on_enter([this, &table] { console.log("Selected entity " + std::to_string(table.selected_row())); });
    objects.text("100,000 rows. Click a heading to sort or drag its edge to resize.");

    watch.pin("Frame rate", &fps);
    watch.pin("Frame time (ms)", &frame_ms);
    watch.pin("Speed", &speed);
    watch.pin("Mass", &mass);
    watch.pin("Copies", &copies);
    watch.pin("Health", &health);
    watch.pin("Enabled", &enabled);
    watch.pin("Position X", &position[0]);
    watch.pin("Position Y", &position[1]);
    watch.pin("Position Z", &position[2]);
    profile.text("CPU scopes measure this demo. GPU spans come from the host renderer.");
    profile.button("Reset zoom", [this] { timeline.reset_view(); });
    for (int y = 0; y < image_size; ++y)
      for (int x = 0; x < image_size; ++x)
      {
        auto i = y * image_size + x;
        pixels[i * 4] = static_cast<unsigned char>(x * 4);
        pixels[i * 4 + 1] = static_cast<unsigned char>(y * 4);
        pixels[i * 4 + 2] = (x / 8 + y / 8) % 2 ? 215 : 64;
        pixels[i * 4 + 3] = 255;
        depth[i] = std::hypot(x - 32.f, y - 32.f) / 46.f;
      }
    texture.set_rgba8(pixels.data(), image_size, image_size);
    preview.checkbox("View depth", &depth_view).on_change([this]
    {
      if (depth_view)
        texture.set_depth(depth.data(), image_size, image_size);
      else
        texture.set_rgba8(pixels.data(), image_size, image_size);
    });
    preview.button("Reset zoom", [this] { texture.reset_view(); });
    memory.text("RGBA8 pixel buffer from the Texture tab");
    memory.add<ui_memory_view>(pixels.data(), pixels.size(), 9);
  }

public:
  ui_workspace workspace;
  bool hide_cursor() const { return style->m_hide_os_cursor; }

  demo_session()
  {
    style->m_hide_os_cursor = false;
    main->set_dimensions({24, 24, 844, 510});
    performance->button("Toggle developer tools", [this] { toggle_tools(); }).set_tooltip("Change the shortcut in Tools. Default: F2");
    workspace.add("main", main);
    workspace.add("tools", tools);
    tools->set_visible(false);
    tools->set_closable(true);
    add_console();
    add_settings();
    add_views();
  }

  void input(ui_input& event)
  {
    bool function_key = event.key >= ui_key_f1 && event.key <= ui_key_f12;
    if (shortcut && event.key == shortcut && !binding->capturing() && (function_key || !workspace.wants_keyboard()))
    {
      toggle_tools();
      event.handled = true;
      return;
    }
    auto mouse = event.mouse;
    if (scaled)
      event.mouse = scaled->to_logical(mouse);
    workspace.input(event);
    event.mouse = mouse;
  }

  void frame(const std::shared_ptr<ui_draw>& draw, ui_dimension bounds, float scale)
  {
    auto now = clock::now();
    float dt = last == clock::time_point() ? 0.f : std::chrono::duration<float>(now - last).count();
    last = now;
    frame_ms = dt * 1000.f;
    static const float factors[] = {0.8f, 1.f, 1.25f, 1.5f};
    scale *= factors[scale_index];
    if (draw != native || (scaled ? scaled->scale() : 1.f) != scale)
    {
      native = draw;
      scaled = scale == 1.f ? nullptr : std::make_shared<ui_scaled_draw>(draw, scale);
      style->m_metrics = scaled ? scaled : native;
    }
    timeline.begin_frame();
    {
      ui_cpu_scope scope(timeline, "Metrics");
      if (frame_ms > 0.f)
        distribution.add_frame(frame_ms);
      workspace.hud.tick(dt);
      if (hud)
      {
        char value[32];
        std::snprintf(value, sizeof(value), "%.1f", fps);
        workspace.hud.metric("FPS", value);
      }
      else
        workspace.hud.clear_metrics();
    }
    {
      ui_cpu_scope scope(timeline, "UI layout");
      workspace.think(style, scaled ? scaled->to_logical(bounds) : bounds);
    }
    fps = performance->fps();
    workspace.render(style->m_metrics);
  }
};

std::unique_ptr<demo_session> session;
}

void demo_init() { session.reset(new demo_session()); }
void demo_shutdown() { session.reset(); }
void demo_input(ui_input& input) { if (session) session->input(input); }
void demo_frame(std::shared_ptr<ui_draw> draw, ui_dimension bounds, float scale) { session->frame(draw, bounds, scale); }
bool demo_hide_cursor() { return session && session->hide_cursor(); }
bool demo_wants_mouse() { return session && session->workspace.wants_mouse(); }
bool demo_wants_keyboard() { return session && session->workspace.wants_keyboard(); }
