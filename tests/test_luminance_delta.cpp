#include <cassert>
#include <cmath>

#include "safeview/analysis/luminance_delta.h"

namespace {

safeview::analysis::DownsampledFrame MakeFrame(uint32_t width, uint32_t height, uint8_t value) {
  safeview::analysis::DownsampledFrame frame{};
  frame.width = width;
  frame.height = height;
  frame.luma.assign(static_cast<size_t>(width) * height, value);
  return frame;
}

}  // namespace

int main() {
  const uint32_t width = 4;
  const uint32_t height = 4;

  auto prev = MakeFrame(width, height, 10);
  auto curr = MakeFrame(width, height, 20);

  auto metrics = safeview::analysis::ComputeLuminanceDelta(prev, curr, 5);

  assert(metrics.width == width);
  assert(metrics.height == height);
  assert(metrics.delta_map.size() == width * height);
  assert(metrics.pixels_over_threshold == width * height);
  assert(metrics.max_delta == 10.0f);
  assert(std::fabs(metrics.mean_delta - 10.0f) < 0.001f);
  assert(std::fabs(metrics.rms_delta - 10.0f) < 0.001f);

  for (size_t i = 0; i < metrics.delta_map.size(); ++i) {
    assert(metrics.delta_map[i] == 10);
  }

  auto steady = safeview::analysis::ComputeLuminanceDelta(curr, curr, 1);
  assert(steady.max_delta == 0.0f);
  assert(steady.pixels_over_threshold == 0);
  assert(std::fabs(steady.mean_delta) < 0.001f);
  assert(std::fabs(steady.rms_delta) < 0.001f);

  return 0;
}
