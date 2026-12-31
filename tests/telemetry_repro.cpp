#include "../src/ui_frame_stats.h"
#include "../src/ui_plot.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

int main()
{
  ui_frame_stats stats(3, 10.f);
  ui_plot plot("Frame time", 3, 90.f, "ms");
  for (auto ms : {30.f, 10.f, 5.f})
  {
    stats.add_frame(ms);
    plot.add_sample(ms);
  }
  assert(std::fabs(stats.fps() - 1000.f / 15.f) < 0.001f);
  assert(stats.mean_ms() == 15.f && stats.worst_ms() == 30.f && stats.over_budget() == 1);

  for (auto invalid : {std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
  {
    stats.add_frame(invalid);
    plot.add_sample(invalid);
  }
  stats.add_frame(0.f);
  stats.add_frame(-5.f);
  stats.add_frame(9.f);
  plot.add_sample(9.f);
  assert(stats.fps() == 125.f && stats.mean_ms() == 8.f);
  assert(stats.over_budget() == 0 && stats.worst_ms() == 10.f);
  assert(plot.sample_count() == 3 && plot.sample(0) == 10.f && plot.sample(2) == 9.f);

  stats.clear();
  plot.clear();
  assert(stats.sample_count() == 0 && stats.fps() == 0.f && stats.worst_ms() == 0.f);
  assert(plot.sample_count() == 0);
  stats.add_frame(4.f);
  plot.add_sample(-5.f);
  assert(stats.fps() == 250.f && stats.worst_ms() == 4.f && plot.sample(0) == -5.f);

  ui_plot disabled("Queue", 0);
  ui_frame_stats empty(0);
  disabled.add_sample(5.f);
  empty.add_frame(5.f);
  assert(disabled.sample_count() == 0 && empty.sample_count() == 0);

  ui_plot single("Queue", 1);
  single.add_sample(1.f);
  single.add_sample(0.f);
  assert(single.sample_count() == 1 && single.sample(0) == 0.f);
  std::puts("PASS: frame budget, rolling average, eviction, non-finite samples and reset");
}
