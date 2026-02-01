#include "safeview/analysis/flash_frequency_detector.h"

#include <algorithm>
#include <cmath>

namespace safeview::analysis {

FlashFrequencyDetector::FlashFrequencyDetector(FlashFrequencyConfig config)
    : config_(config) {}

void FlashFrequencyDetector::addSample(uint64_t timestamp_ns,
                                       float mean_luma,
                                       uint32_t pixels_over_threshold,
                                       uint32_t total_pixels) {
  if (total_pixels == 0) {
    return;
  }
  const float ratio = static_cast<float>(pixels_over_threshold) /
                      static_cast<float>(total_pixels);
  samples_.push_back({timestamp_ns, mean_luma, ratio});
  prune(timestamp_ns);
}

void FlashFrequencyDetector::prune(uint64_t latest_ns) {
  const uint64_t window_ns = static_cast<uint64_t>(config_.window_ms) * 1000000ULL;
  if (window_ns == 0) {
    return;
  }
  const uint64_t min_ts = latest_ns > window_ns ? latest_ns - window_ns : 0;
  auto it = std::lower_bound(samples_.begin(), samples_.end(), min_ts,
                             [](const Sample& sample, uint64_t ts) {
                               return sample.timestamp_ns < ts;
                             });
  if (it != samples_.begin()) {
    samples_.erase(samples_.begin(), it);
  }
}

FlashFrequencyResult FlashFrequencyDetector::analyze() const {
  FlashFrequencyResult result{};
  if (samples_.size() < 4) {
    return result;
  }

  const uint64_t first_ts = samples_.front().timestamp_ns;
  const uint64_t last_ts = samples_.back().timestamp_ns;
  if (last_ts <= first_ts) {
    return result;
  }

  float sum = 0.0f;
  float min_luma = samples_.front().mean_luma;
  float max_luma = samples_.front().mean_luma;
  float ratio_sum = 0.0f;

  for (const auto& sample : samples_) {
    sum += sample.mean_luma;
    min_luma = std::min(min_luma, sample.mean_luma);
    max_luma = std::max(max_luma, sample.mean_luma);
    ratio_sum += sample.over_ratio;
  }

  const float count = static_cast<float>(samples_.size());
  const float mean = sum / count;
  const float amplitude = max_luma - min_luma;
  result.sample_count = static_cast<uint32_t>(samples_.size());
  result.full_screen = (ratio_sum / count) >= config_.full_screen_ratio;

  if (amplitude < config_.min_amplitude) {
    return result;
  }

  int crossings = 0;
  float prev = samples_.front().mean_luma - mean;
  for (size_t i = 1; i < samples_.size(); ++i) {
    float current = samples_[i].mean_luma - mean;
    if ((prev <= 0.0f && current > 0.0f) || (prev >= 0.0f && current < 0.0f)) {
      crossings++;
    }
    prev = current;
  }

  if (crossings < 2) {
    return result;
  }

  const float duration_sec = static_cast<float>(last_ts - first_ts) * 1e-9f;
  if (duration_sec <= 0.0f) {
    return result;
  }

  const float frequency = static_cast<float>(crossings) / (2.0f * duration_sec);
  if (frequency < config_.min_hz || frequency > config_.max_hz) {
    return result;
  }

  const float amplitude_score = std::min(1.0f, amplitude / config_.min_amplitude);
  const float crossing_score = std::min(1.0f, static_cast<float>(crossings) / 6.0f);

  result.detected = true;
  result.frequency_hz = frequency;
  result.confidence = std::min(1.0f, amplitude_score * crossing_score);
  return result;
}

}  // namespace safeview::analysis
