#pragma once

#include <cstdint>
#include <vector>

namespace safeview::analysis {

struct FlashFrequencyConfig {
  uint32_t window_ms = 1000;
  float min_hz = 3.0f;
  float max_hz = 60.0f;
  float min_amplitude = 5.0f;
  float full_screen_ratio = 0.7f;
};

struct FlashFrequencyResult {
  bool detected = false;
  float frequency_hz = 0.0f;
  float confidence = 0.0f;
  bool full_screen = false;
  uint32_t sample_count = 0;
};

class FlashFrequencyDetector {
 public:
  explicit FlashFrequencyDetector(FlashFrequencyConfig config = {});

  void addSample(uint64_t timestamp_ns,
                 float mean_luma,
                 uint32_t pixels_over_threshold,
                 uint32_t total_pixels);

  FlashFrequencyResult analyze() const;

 private:
  struct Sample {
    uint64_t timestamp_ns = 0;
    float mean_luma = 0.0f;
    float over_ratio = 0.0f;
  };

  void prune(uint64_t latest_ns);

  FlashFrequencyConfig config_{};
  std::vector<Sample> samples_;
};

}  // namespace safeview::analysis
