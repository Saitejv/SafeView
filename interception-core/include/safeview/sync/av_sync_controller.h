#pragma once

#include <cstdint>

namespace safeview::sync {

enum class ClockSource {
  kVideo,
  kAudio
};

struct SyncDecision {
  int64_t drift_ns = 0;  // audio_time - video_time
  bool should_hold_video = false;
  bool should_hold_audio = false;
};

class AVSyncController {
 public:
  explicit AVSyncController(ClockSource master = ClockSource::kVideo)
      : master_(master) {}

  void setMaster(ClockSource master) { master_ = master; }
  void setMaxDriftNs(int64_t max_drift_ns) { max_drift_ns_ = max_drift_ns; }

  SyncDecision evaluate(uint64_t video_ts, uint64_t audio_ts) const {
    SyncDecision decision{};
    decision.drift_ns = static_cast<int64_t>(audio_ts) - static_cast<int64_t>(video_ts);

    if (decision.drift_ns > max_drift_ns_) {
      decision.should_hold_audio = true;
    } else if (decision.drift_ns < -max_drift_ns_) {
      decision.should_hold_video = true;
    }

    return decision;
  }

 private:
  ClockSource master_ = ClockSource::kVideo;
  int64_t max_drift_ns_ = 10000000;  // 10 ms
};

}  // namespace safeview::sync
