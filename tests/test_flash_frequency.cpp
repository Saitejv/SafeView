#include <cassert>
#include <cmath>

#include "safeview/analysis/flash_frequency_detector.h"

namespace {

void FeedSquareWave(safeview::analysis::FlashFrequencyDetector& detector,
                    float frequency_hz,
                    uint64_t start_ns,
                    float duration_sec,
                    float low,
                    float high,
                    uint32_t pixels_over,
                    uint32_t total_pixels) {
  const float fps = 60.0f;
  const uint64_t step_ns = static_cast<uint64_t>(1e9f / fps);
  const uint32_t total_frames = static_cast<uint32_t>(duration_sec * fps);
  for (uint32_t i = 0; i < total_frames; ++i) {
    const float t = static_cast<float>(i) / fps;
    const float phase = std::fmod(t * frequency_hz, 1.0f);
    const float value = phase < 0.5f ? high : low;
    detector.addSample(start_ns + static_cast<uint64_t>(i) * step_ns,
                       value,
                       pixels_over,
                       total_pixels);
  }
}

}  // namespace

int main() {
  safeview::analysis::FlashFrequencyConfig config{};
  config.window_ms = 1000;
  config.min_hz = 3.0f;
  config.max_hz = 60.0f;
  config.min_amplitude = 5.0f;
  config.full_screen_ratio = 0.7f;

  safeview::analysis::FlashFrequencyDetector detector(config);
  FeedSquareWave(detector, 10.0f, 0, 1.0f, 40.0f, 200.0f, 100, 100);

  auto result = detector.analyze();
  assert(result.detected);
  assert(std::fabs(result.frequency_hz - 10.0f) < 1.0f);
  assert(result.full_screen);

  safeview::analysis::FlashFrequencyDetector partial(config);
  FeedSquareWave(partial, 8.0f, 0, 1.0f, 80.0f, 140.0f, 20, 100);
  auto partial_result = partial.analyze();
  assert(partial_result.detected);
  assert(std::fabs(partial_result.frequency_hz - 8.0f) < 1.0f);
  assert(!partial_result.full_screen);

  safeview::analysis::FlashFrequencyDetector steady(config);
  FeedSquareWave(steady, 1.0f, 0, 1.0f, 100.0f, 105.0f, 0, 100);
  auto steady_result = steady.analyze();
  assert(!steady_result.detected);

  return 0;
}
