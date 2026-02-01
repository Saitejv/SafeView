#pragma once

#include <cstdint>
#include <vector>

#include "safeview/analysis/frame_downsampler.h"

namespace safeview::analysis {

struct LuminanceDeltaMetrics {
  uint32_t width = 0;
  uint32_t height = 0;
  float mean_delta = 0.0f;
  float rms_delta = 0.0f;
  float max_delta = 0.0f;
  uint32_t pixels_over_threshold = 0;
  std::vector<uint8_t> delta_map;
};

LuminanceDeltaMetrics ComputeLuminanceDelta(const DownsampledFrame& prev,
                                            const DownsampledFrame& curr,
                                            uint8_t threshold = 10);

}  // namespace safeview::analysis
