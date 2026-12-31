#include "ui_diagnostics.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace
{
float row_height(const ui_object& control, const ui_style& style)
{
  auto value = style.m_value_font.resolve(control.get_font(style));
  return std::fmax(control.ui_object::get_row_height(style), style.line_height(value));
}

ui_dimension bounds(ui_object& control, const ui_style& style)
{
  auto area = control.get_dimensions();
  area.m_w -= style.m_padding;
  return area;
}

ui_dimension body(ui_object& control, const ui_style& style, float gutter, bool axis)
{
  auto area = bounds(control, style);
  auto row = row_height(control, style);
  auto header = row + style.m_padding;
  return {area.m_x + gutter, area.m_y + header, area.m_w - gutter, area.m_h - header - (axis ? row : 0.f)};
}

void heading(ui_draw& draw, ui_object& control, const ui_style& style, const char* title, const char* detail,
  const char* compact = nullptr)
{
  auto area = bounds(control, style);
  auto font = control.get_font(style);
  auto value = style.m_value_font.resolve(font);
  auto row = row_height(control, style);
  auto width = draw.measure_text(detail, value);
  auto gap = 2.f * style.m_padding;
  if (compact && width + gap + draw.measure_text(title, font) > area.m_w)
  {
    detail = compact;
    width = draw.measure_text(detail, value);
  }
  draw.draw_text(detail, area.m_x + std::fmax(0.f, area.m_w - width), area.m_y, style.m_text, value, row);
  area.m_w -= width + gap;
  if (area.m_w > 0.f)
  {
    draw.push_clip(area);
    draw.draw_text(title, area.m_x, area.m_y, style.m_text, font, row);
    draw.pop_clip();
  }
}

void view_heading(ui_draw& draw, ui_diagnostic_view& control, const ui_style& style, const char* title)
{
  char zoom[24], hint[64];
  std::snprintf(zoom, sizeof(zoom), "%.3gx", control.zoom());
  std::snprintf(hint, sizeof(hint), "Wheel zoom   Drag pan   %s", zoom);
  heading(draw, control, style, title, hint, zoom);
}

void time_axis(ui_draw& draw, const ui_style& style, ui_dimension area, ui_font font, double low, double high,
  bool overflow = false)
{
  char label[48];
  auto color = style.text_tint(0.78f);
  auto grid = style.text_tint(0.15f);
  auto right = area.m_x + area.m_w;
  auto bottom = area.m_y + area.m_h;
  std::snprintf(label, sizeof(label), overflow ? "%.5g+ ms" : "%.5g ms", high);
  auto end = right - draw.measure_text(label, font);
  draw.draw_text(label, std::fmax(area.m_x, end), bottom, color, font);
  auto next = area.m_x;
  auto steps = area.m_w > 500.f ? 8 : 4;
  for (int i = 0; i < steps; ++i)
  {
    auto t = static_cast<float>(i) / steps;
    auto x = area.m_x + area.m_w * t;
    draw.draw_line(x, area.m_y, x, bottom, grid);
    std::snprintf(label, sizeof(label), "%.5g", low + (high - low) * t);
    auto width = draw.measure_text(label, font);
    auto left = i ? x - width * 0.5f : x;
    if (left >= next && left + width + style.m_padding < end)
    {
      draw.draw_text(label, left, bottom, color, font);
      next = left + width + style.m_padding;
    }
  }
  draw.draw_line(right, area.m_y, right, bottom, grid);
}

float center(float position, float viewport, float extent)
{
  auto half = std::fmin(0.5f, viewport * 0.5f / extent);
  return std::fmax(half, std::fmin(1.f - half, position));
}

bool valid_span(double start, double duration)
{
  return start >= 0. && duration > 0. && std::isfinite(start + duration);
}
}

bool ui_diagnostic_view::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  return true;
}

float ui_diagnostic_view::get_min_width(std::shared_ptr<ui_style> style)
{
  return style->measure_text("(888, 888)  255 255 255 255", style->m_value_font.resolve(get_font(*style))) + 3.f * style->m_padding;
}

void ui_diagnostic_view::reset_view()
{
  m_zoom = 1.f;
  m_center_x = m_center_y = 0.5f;
  m_dragging = false;
}

void ui_diagnostic_view::cancel_input()
{
  ui_control::cancel_input();
  m_mouse = {};
  m_dragging = false;
}

ui_dimension ui_diagnostic_view::project(view v) const
{
  auto x = v.area.m_x + v.area.m_w * 0.5f - center(m_center_x, v.area.m_w, v.width) * v.width;
  auto y = v.area.m_y + v.area.m_h * 0.5f - center(m_center_y, v.area.m_h, v.height) * v.height;
  return {x, y, v.width, v.height};
}

void ui_diagnostic_view::input(ui_input& input)
{
  if (input.keyboard())
    return;
  auto previous = m_mouse;
  m_mouse = input.mouse;
  auto press = take_fresh_press(input);
  if (!m_dragging && (input.handled || (!press && !m_mouse.wheel_delta && !m_mouse.buttons[ui_button_double])))
    return;
  auto style = get_style();
  if (!style)
    return;
  auto v = layout(*style);
  if (v.area.m_w <= 0.f || v.area.m_h <= 0.f || v.width <= 0.f || v.height <= 0.f)
  {
    m_dragging = false;
    return;
  }
  auto image = project(v);
  if (m_dragging)
    m_dragging = m_mouse.buttons[ui_button_left];
  else
  {
    if (!(UI_IN_AREA(m_mouse, v.area)))
      return;
    if (m_mouse.buttons[ui_button_double])
    {
      reset_view();
      input.handled = true;
      return;
    }
    if (!m_mouse.wheel_delta)
    {
      if (m_zoom > 1.f)
        m_dragging = input.handled = true;
      return;
    }
    auto zoom = std::fmax(1.f, std::fmin(4096.f, m_zoom * std::pow(1.5f, m_mouse.wheel_delta / 40.f)));
    if (m_zoom == zoom)
      return;
    m_zoom = zoom;
    v = layout(*style);
    previous = m_mouse;
  }

  auto u = (previous.pos_x - image.m_x) / image.m_w;
  auto w = (previous.pos_y - image.m_y) / image.m_h;
  auto dx = m_mouse.pos_x - v.area.m_x - v.area.m_w * 0.5f;
  auto dy = m_mouse.pos_y - v.area.m_y - v.area.m_h * 0.5f;
  m_center_x = center(u - dx / v.width, v.area.m_w, v.width);
  m_center_y = center(w - dy / v.height, v.area.m_h, v.height);
  input.handled = true;
}

void ui_profiler::begin_frame()
{
  m_order.clear();
  m_end_ms = 0.;
  m_rows[0] = m_rows[1] = 0;
  m_dirty = false;
  m_epoch = clock::now();
}

std::size_t ui_profiler::append(const char* label, double start_ms, double duration_ms, bool gpu)
{
  auto index = m_order.size();
  if (index == m_spans.size())
    m_spans.emplace_back();
  auto& event = m_spans[index];
  event.label = label ? label : "";
  event.start_ms = start_ms;
  event.duration_ms = duration_ms;
  event.gpu = gpu;
  m_order.push_back(index);
  m_dirty = true;
  return index;
}

void ui_profiler::add_cpu(const char* label, double start_ms, double duration_ms)
{
  if (valid_span(start_ms, duration_ms))
    append(label, start_ms, duration_ms, false);
}

void ui_profiler::add_gpu(const char* label, double start_ms, double duration_ms)
{
  if (valid_span(start_ms, duration_ms))
    append(label, start_ms, duration_ms, true);
}

ui_cpu_scope::ui_cpu_scope(ui_profiler& profiler, const char* label)
  : m_profiler(profiler), m_index(profiler.append(label, 0., 0., false)), m_start(ui_profiler::clock::now())
{
}

ui_cpu_scope::~ui_cpu_scope()
{
  using ms = std::chrono::duration<double, std::milli>;
  auto end = ui_profiler::clock::now();
  auto& event = m_profiler.m_spans[m_index];
  event.start_ms = ms(m_start - m_profiler.m_epoch).count();
  event.duration_ms = ms(end - m_start).count();
}

void ui_profiler::arrange()
{
  auto earlier = [this](std::size_t i, std::size_t j)
  {
    auto& a = m_spans[i];
    auto& b = m_spans[j];
    if (a.gpu != b.gpu)
      return !a.gpu;
    if (a.start_ms != b.start_ms)
      return a.start_ms < b.start_ms;
    return a.duration_ms > b.duration_ms;
  };
  if (!std::is_sorted(m_order.begin(), m_order.end(), earlier))
    std::sort(m_order.begin(), m_order.end(), earlier);
  bool gpu = false;
  m_tracks.clear();
  for (auto index : m_order)
  {
    auto& event = m_spans[index];
    if (event.gpu != gpu)
    {
      gpu = event.gpu;
      m_tracks.clear();
    }
    std::size_t track = 0;
    while (track < m_tracks.size() && m_tracks[track] > event.start_ms)
      ++track;
    if (track == m_tracks.size())
      m_tracks.push_back(0.);
    event.track = track;
    m_tracks[track] = event.start_ms + event.duration_ms;
    m_end_ms = std::fmax(m_end_ms, m_tracks[track]);
    m_rows[gpu] = m_tracks.size();
  }
  m_dirty = false;
}

float ui_profiler::get_row_height(const ui_style& style) const
{
  return std::fmax(m_height, 4.f * row_height(*this, style) + style.m_padding + 6.f);
}

ui_diagnostic_view::view ui_profiler::layout(const ui_style& style)
{
  auto font = get_font(style);
  auto gutter = std::fmax(style.measure_text("CPU", font), style.measure_text("GPU", font)) + style.m_padding;
  auto area = body(*this, style, gutter, true);
  return {area, m_order.empty() ? 0.f : area.m_w * zoom(), area.m_h};
}

void ui_profiler::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style)
    return;
  auto v = layout(*style);
  auto area = v.area;
  if (area.m_w <= 0.f || area.m_h <= 0.f)
    return;
  if (m_dirty)
    arrange();
  auto font = get_font(*style);
  auto value = style->m_value_font.resolve(font);
  auto lane = area.m_h * 0.5f;
  draw->push_clip(bounds(*this, *style));
  draw->draw_rectangle(area, style->m_foreground);
  for (int i = 0; i < 2; ++i)
  {
    auto y = area.m_y + i * lane;
    draw->draw_text(i ? "GPU" : "CPU", get_dimensions().m_x, y, style->m_text, font, lane);
    if (!m_rows[i])
      draw->draw_text("No spans", area.m_x + style->m_padding, y, style->text_tint(0.65f), value, lane);
  }
  draw->draw_line(area.m_x, area.m_y + lane, area.m_x + area.m_w, area.m_y + lane, style->m_background);
  const span* hovered = nullptr;
  if (m_end_ms > 0.)
  {
    auto image = project(v);
    auto low = (area.m_x - image.m_x) / image.m_w;
    auto high = (area.m_x + area.m_w - image.m_x) / image.m_w;
    time_axis(*draw, *style, area, value, low * m_end_ms, std::fmin(1.f, high) * m_end_ms);
    auto text_height = draw->line_height(font);
    draw->push_clip(area);
    ui_dimension clip;
    draw->get_clip(clip);
    for (auto index : m_order)
    {
      auto& event = m_spans[index];
      auto from = event.start_ms / m_end_ms;
      auto to = (event.start_ms + event.duration_ms) / m_end_ms;
      if (to <= low || from >= high)
        continue;
      auto h = lane / m_rows[event.gpu];
      auto y = area.m_y + event.gpu * lane + event.track * h;
      auto left = std::fmax(area.m_x, image.m_x + static_cast<float>(from * image.m_w));
      auto right = std::fmin(area.m_x + area.m_w, image.m_x + static_cast<float>(to * image.m_w));
      auto gap = std::fmin(1.f, h * 0.1f);
      ui_dimension bar(left, y + gap, std::fmax(1.f, right - left - 1.f), h - 2.f * gap);
      if (bar.m_x + bar.m_w <= clip.m_x || bar.m_x >= clip.m_x + clip.m_w ||
          bar.m_y + bar.m_h <= clip.m_y || bar.m_y >= clip.m_y + clip.m_h)
        continue;
      auto hot = m_mouse.pos_x >= bar.m_x && m_mouse.pos_x < bar.m_x + bar.m_w &&
        m_mouse.pos_y >= bar.m_y && m_mouse.pos_y < bar.m_y + bar.m_h && (UI_IN_AREA(m_mouse, clip));
      if (hot)
        hovered = &event;
      auto color = event.gpu ? style->text_tint(0.72f) : style->m_accent;
      draw->draw_rectangle(bar, hot ? style->m_text : color);
      if (bar.m_h >= text_height && bar.m_w > 2.f * style->m_padding &&
          draw->measure_text(event.label.c_str(), font) + 2.f * style->m_padding <= bar.m_w)
        draw->draw_text(event.label.c_str(), left + style->m_padding, bar.m_y, style->m_background, font, bar.m_h);
    }
    draw->pop_clip();
  }
  if (hovered)
  {
    char detail[96], compact[64];
    std::snprintf(detail, sizeof(detail), "%.6g ms @ %.6g ms", hovered->duration_ms, hovered->start_ms);
    std::snprintf(compact, sizeof(compact), "%.6g@%.6g ms", hovered->duration_ms, hovered->start_ms);
    heading(*draw, *this, *style, hovered->label.c_str(), detail, compact);
  }
  else
    view_heading(*draw, *this, *style, "Profiler");
  draw->pop_clip();
}

ui_histogram::ui_histogram(std::size_t capacity, int bins, float limit_ms, float height)
  : m_history(capacity), m_bins(static_cast<std::size_t>(bins > 0 ? bins : 1) + 1),
    m_limit_ms(std::isfinite(limit_ms) && limit_ms > 0.f ? limit_ms : 40.f), m_height(height)
{
}

void ui_histogram::add_frame(float milliseconds)
{
  if (m_history.empty() || !std::isfinite(milliseconds) || milliseconds <= 0.f)
    return;
  if (m_count == m_history.size())
    --m_bins[m_history[m_next]];
  else
    ++m_count;
  auto overflow = m_bins.size() - 1;
  auto bin = milliseconds >= m_limit_ms ? overflow :
    static_cast<std::size_t>(static_cast<double>(milliseconds) * overflow / m_limit_ms);
  ++m_bins[bin];
  m_history[m_next] = bin;
  if (++m_next == m_history.size())
    m_next = 0;
}

void ui_histogram::clear()
{
  std::fill(m_bins.begin(), m_bins.end(), 0);
  m_next = m_count = 0;
}

bool ui_histogram::think(std::shared_ptr<ui_style> style)
{
  set_style(style);
  return true;
}

float ui_histogram::get_row_height(const ui_style& style) const
{
  return std::fmax(m_height, 4.f * row_height(*this, style) + style.m_padding);
}

float ui_histogram::get_min_width(std::shared_ptr<ui_style> style)
{
  return style->measure_text("Frame times   240 frames", style->m_value_font.resolve(get_font(*style))) + 3.f * style->m_padding;
}

void ui_histogram::input(ui_input& input)
{
  if (!input.keyboard())
    m_mouse = input.mouse;
}

void ui_histogram::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style)
    return;
  auto font = style->m_value_font.resolve(get_font(*style));
  char peak[32], text[96];
  auto maximum = *std::max_element(m_bins.begin(), m_bins.end());
  std::snprintf(peak, sizeof(peak), "%zu", maximum);
  auto gutter = std::fmax(draw->measure_text("000", font), draw->measure_text(peak, font)) + style->m_padding;
  auto area = body(*this, *style, gutter, true);
  if (area.m_w <= 0.f || area.m_h <= 0.f)
    return;
  draw->push_clip(bounds(*this, *style));
  draw->draw_rectangle(area, style->m_foreground);
  auto axis = area;
  auto step = area.m_w / m_bins.size();
  axis.m_w -= step;
  time_axis(*draw, *style, axis, font, 0., m_limit_ms, true);
  auto bottom = area.m_y + area.m_h;
  auto tint = style->text_tint(0.78f);
  if (maximum)
    draw->draw_text(peak, get_dimensions().m_x, area.m_y, tint, font);
  draw->draw_text("0", get_dimensions().m_x, bottom - draw->line_height(font), tint, font);
  auto hovered = m_bins.size();
  ui_dimension clip;
  draw->get_clip(clip);
  if ((UI_IN_AREA(m_mouse, area)) && (UI_IN_AREA(m_mouse, clip)))
    hovered = static_cast<std::size_t>((m_mouse.pos_x - area.m_x) / step);
  auto overflow = m_bins.size() - 1;
  auto count = hovered < m_bins.size() ? m_bins[hovered] : m_count;
  auto frames = count == 1 ? "frame" : "frames";
  if (hovered < m_bins.size())
  {
    auto width = static_cast<double>(m_limit_ms) / overflow;
    if (hovered == overflow)
      std::snprintf(text, sizeof(text), "%zu %s  >= %.5g ms", count, frames, m_limit_ms);
    else
      std::snprintf(text, sizeof(text), "%zu %s  [%.5g, %.5g) ms", count, frames, hovered * width, (hovered + 1) * width);
    draw->draw_rectangle({area.m_x + hovered * step, area.m_y, step, area.m_h}, style->text_tint(0.18f));
  }
  else
    std::snprintf(text, sizeof(text), "%zu %s", count, frames);
  for (std::size_t i = 0; i < m_bins.size(); ++i)
  {
    if (!m_bins[i])
      continue;
    auto h = std::fmax(1.f, area.m_h * m_bins[i] / maximum);
    auto color = i == overflow ? style->m_accent : style->text_tint(0.62f);
    auto gap = std::fmin(step * 0.08f, 1.f);
    draw->draw_rectangle({area.m_x + i * step + gap, bottom - h, step - gap * 2.f, h}, i == hovered ? style->m_text : color);
  }
  heading(*draw, *this, *style, "Frame times", text);
  draw->pop_clip();
}

void ui_texture_view::set_source(const void* native, const void* pixels, int width, int height, std::size_t stride, bool depth)
{
  auto limit = (std::numeric_limits<std::size_t>::max)();
  if ((!native && !pixels) || width <= 0 || height <= 0 || static_cast<std::size_t>(width) > limit / 4)
  {
    clear();
    return;
  }
  auto bytes = static_cast<std::size_t>(width) * 4;
  if (!stride)
    stride = bytes;
  if (pixels && (stride < bytes || static_cast<std::size_t>(height - 1) > (limit - bytes) / stride))
  {
    clear();
    return;
  }
  if (width != m_width_px || height != m_height_px)
    reset_view();
  m_width_px = width;
  m_height_px = height;
  m_native = native;
  m_pixels = static_cast<const unsigned char*>(pixels);
  m_depth = depth;
  m_stride = stride;
}

void ui_texture_view::set_rgba8(const void* pixels, int width, int height, std::size_t stride_bytes, const void* native)
{
  set_source(native, pixels, width, height, stride_bytes, false);
}

void ui_texture_view::set_depth(const float* pixels, int width, int height, std::size_t stride_bytes, const void* native)
{
  set_source(native, pixels, width, height, stride_bytes, true);
}

void ui_texture_view::set_texture(const void* native, int width, int height)
{
  set_source(native, nullptr, width, height, 0, false);
}

void ui_texture_view::clear()
{
  m_native = m_pixels = nullptr;
  m_width_px = m_height_px = 0;
  reset_view();
}

float ui_texture_view::get_row_height(const ui_style& style) const
{
  return std::fmax(m_height, 3.f * row_height(*this, style) + style.m_padding);
}

ui_diagnostic_view::view ui_texture_view::layout(const ui_style& style)
{
  auto area = body(*this, style, 0.f, false);
  auto scale = m_width_px ? zoom() * std::fmin(area.m_w / m_width_px, area.m_h / m_height_px) : 0.f;
  return {area, m_width_px * scale, m_height_px * scale};
}

const unsigned char* ui_texture_view::pixel(int x, int y) const
{
  return m_pixels + m_stride * y + 4 * static_cast<std::size_t>(x);
}

namespace
{
float read_depth(const unsigned char* pixel)
{
  float value;
  std::memcpy(&value, pixel, sizeof(value));
  return value;
}

ui_color pixel_color(const unsigned char* pixel, bool depth, ui_color background)
{
  if (depth)
  {
    auto value = read_depth(pixel);
    if (!std::isfinite(value))
      return {255, 0, 255, 255};
    auto gray = std::fmax(0.f, std::fmin(1.f, value)) * 255.f;
    return {gray, gray, gray, 255};
  }
  auto alpha = pixel[3] / 255.f;
  return {background.m_r + (pixel[0] - background.m_r) * alpha,
    background.m_g + (pixel[1] - background.m_g) * alpha,
    background.m_b + (pixel[2] - background.m_b) * alpha, 255};
}

struct sample_axis
{
  int first, last, count;
  double source_step, step, offset;

  sample_axis(float position, float extent, float uv, float length, int pixels, double spacing)
  {
    count = static_cast<int>(std::fmin(static_cast<double>(pixels), std::ceil(extent / spacing)));
    first = static_cast<int>(std::floor(static_cast<double>(uv) * count));
    last = static_cast<int>(std::ceil(std::fmin(1., static_cast<double>(uv) + length) * count));
    source_step = static_cast<double>(pixels) / count;
    step = static_cast<double>(extent) / count;
    offset = position;
  }
  int source(int index) const { return static_cast<int>((index + 0.5) * source_step); }
  float edge(int index) const
  {
    auto position = offset + index * step;
    return static_cast<float>(index == 0 || index == count ? position : std::round(position));
  }
};
}

void ui_texture_view::draw_pixels(ui_draw& draw, ui_dimension image, ui_dimension uv, ui_color background) const
{
  // Keep the portable preview bounded even for full-size render targets.
  auto spacing = std::fmax(1., std::sqrt(image.m_w * uv.m_w * image.m_h * uv.m_h / 16384.));
  sample_axis cols(image.m_x, image.m_w, uv.m_x, uv.m_w, m_width_px, spacing);
  sample_axis rows(image.m_y, image.m_h, uv.m_y, uv.m_h, m_height_px, spacing);
  for (int j = rows.first; j < rows.last; ++j)
  {
    auto y = rows.source(j);
    auto top = rows.edge(j);
    auto height = rows.edge(j + 1) - top;
    for (auto i = cols.first; i < cols.last; )
    {
      auto left = cols.edge(i);
      auto sample = pixel(cols.source(i), y);
      ++i;
      while (i < cols.last && !std::memcmp(sample, pixel(cols.source(i), y), 4))
        ++i;
      draw.draw_rectangle({left, top, cols.edge(i) - left, height}, pixel_color(sample, m_depth, background));
    }
  }
}

void ui_texture_view::render(std::shared_ptr<ui_draw> draw)
{
  auto style = get_style();
  if (!style)
    return;
  auto v = layout(*style);
  if (v.area.m_w <= 0.f || v.area.m_h <= 0.f)
    return;
  draw->push_clip(bounds(*this, *style));
  draw->draw_rectangle(v.area, style->m_foreground);
  if (!m_width_px)
  {
    heading(*draw, *this, *style, "Texture", "No image");
    draw->pop_clip();
    return;
  }
  auto image = project(v);
  char title[64], detail[96] = {}, compact[64] = {};
  auto format = !m_pixels ? "Texture" : m_depth ? "Depth" : "RGBA8";
  std::snprintf(title, sizeof(title), "%s  %d x %d", format, m_width_px, m_height_px);
  draw->push_clip(v.area);
  draw->push_clip(image);
  ui_dimension dest;
  draw->get_clip(dest);
  if (dest.m_w > 0.f && dest.m_h > 0.f)
  {
    auto u = (dest.m_x - image.m_x) / image.m_w;
    auto t = (dest.m_y - image.m_y) / image.m_h;
    ui_dimension uv(u, t, std::fmin(1.f - u, dest.m_w / image.m_w), std::fmin(1.f - t, dest.m_h / image.m_h));
    if (!m_native || !draw->draw_texture(m_native, dest, uv))
    {
      if (m_pixels)
        draw_pixels(*draw, image, uv, style->m_foreground);
      else
        std::snprintf(detail, sizeof(detail), "Native texture unavailable");
    }
    if (!*detail && (UI_IN_AREA(m_mouse, dest)))
    {
      auto dx = static_cast<double>(image.m_w) / m_width_px;
      auto dy = static_cast<double>(image.m_h) / m_height_px;
      auto x = static_cast<int>(std::fmin(m_width_px - 1., (m_mouse.pos_x - image.m_x) / dx));
      auto y = static_cast<int>(std::fmin(m_height_px - 1., (m_mouse.pos_y - image.m_y) / dy));
      if (!m_pixels)
        std::snprintf(detail, sizeof(detail), "(%d, %d)", x, y);
      else if (m_depth)
        std::snprintf(detail, sizeof(detail), "(%d, %d)  Z %.8g", x, y, read_depth(pixel(x, y)));
      else
      {
        auto p = pixel(x, y);
        std::snprintf(detail, sizeof(detail), "(%d, %d)  RGBA %d %d %d %d", x, y, p[0], p[1], p[2], p[3]);
        std::snprintf(compact, sizeof(compact), "(%d, %d)  #%02X%02X%02X%02X", x, y,
          unsigned(p[0]), unsigned(p[1]), unsigned(p[2]), unsigned(p[3]));
      }
      if (dx >= 5. && dy >= 5.)
      {
        auto x0 = static_cast<float>(image.m_x + x * dx);
        auto y0 = static_cast<float>(image.m_y + y * dy);
        auto x1 = static_cast<float>(x0 + dx);
        auto y1 = static_cast<float>(y0 + dy);
        draw->draw_line(x0, y0, x1, y0, style->m_text);
        draw->draw_line(x0, y1, x1, y1, style->m_text);
        draw->draw_line(x0, y0, x0, y1, style->m_text);
        draw->draw_line(x1, y0, x1, y1, style->m_text);
      }
    }
  }
  draw->pop_clip();
  draw->pop_clip();
  if (*detail)
    heading(*draw, *this, *style, title, detail, *compact ? compact : nullptr);
  else
    view_heading(*draw, *this, *style, title);
  draw->pop_clip();
}
