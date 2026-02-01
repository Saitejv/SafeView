#include "safeview/analysis/luminance_delta.h"

#include <cmath>

namespace safeview::analysis {

LuminanceDeltaMetrics ComputeLuminanceDelta(const DownsampledFrame& prev,
                                            const DownsampledFrame& curr,
                                            uint8_t threshold) {
  LuminanceDeltaMetrics metrics{};
  if (prev.width == 0 || prev.height == 0 || curr.width == 0 || curr.height == 0) {
    return metrics;
  }
  if (prev.width != curr.width || prev.height != curr.height) {
    return metrics;
  }
  if (prev.luma.size() != curr.luma.size()) {
    return metrics;
  }

  metrics.width = curr.width;
  metrics.height = curr.height;
  metrics.delta_map.resize(curr.luma.size());

  uint64_t sum = 0;
  uint64_t sum_sq = 0;
  uint8_t max_delta = 0;
  uint32_t over_threshold = 0;

  for (size_t i = 0; i < curr.luma.size(); ++i) {
    const uint8_t a = prev.luma[i];
    const uint8_t b = curr.luma[i];
    const uint8_t delta = (a >= b) ? static_cast<uint8_t>(a - b)
                                   : static_cast<uint8_t>(b - a);
    metrics.delta_map[i] = delta;
    sum += delta;
    sum_sq += static_cast<uint64_t>(delta) * delta;
    if (delta > max_delta) {
      max_delta = delta;
    }
    if (delta >= threshold) {
      ++over_threshold;
    }
  }

  const float count = static_cast<float>(curr.luma.size());
  metrics.mean_delta = count == 0.0f ? 0.0f : static_cast<float>(sum) / count;
  metrics.rms_delta = count == 0.0f ? 0.0f
                                    : std::sqrt(static_cast<float>(sum_sq) / count);
  metrics.max_delta = static_cast<float>(max_delta);
  metrics.pixels_over_threshold = over_threshold;
  return metrics;
}

}  // namespace safeview::analysis
