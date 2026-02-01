#pragma once

#include <cstdint>

#include "safeview/buffer/audio_ring_buffer.h"
#include "safeview/buffer/video_ring_buffer.h"
#include "safeview/sync/av_sync_controller.h"

namespace safeview::sync {

struct AVOutput {
  bool has_video = false;
  bool has_audio = false;
  SyncDecision decision{};
};

class AVPipeline {
 public:
  AVPipeline(size_t video_capacity,
             size_t audio_capacity,
             uint64_t latency_ns,
             ClockSource master = ClockSource::kVideo)
      : video_(video_capacity, latency_ns),
        audio_(audio_capacity, latency_ns),
        sync_(master) {}

  void setLatency(uint64_t latency_ns) {
    video_.setLatency(latency_ns);
    audio_.setLatency(latency_ns);
  }

  void setMaxDriftNs(int64_t max_drift_ns) { sync_.setMaxDriftNs(max_drift_ns); }

  void pushVideo(const buffer::VideoFrame& frame) { video_.push(frame); }
  void pushAudio(buffer::AudioBuffer buffer) { audio_.push(std::move(buffer)); }

  AVOutput popReady(uint64_t now_ns, buffer::VideoFrame* video_out, buffer::AudioBuffer* audio_out) {
    AVOutput output{};

    const buffer::VideoFrame* video_ready = video_.peekReady(now_ns);
    const buffer::AudioBuffer* audio_ready = audio_.peekReady(now_ns);

    if (!video_ready && !audio_ready) {
      return output;
    }

    if (video_ready && audio_ready) {
      output.decision = sync_.evaluate(video_ready->timestamp_ns, audio_ready->timestamp_ns);
      if (!output.decision.should_hold_video) {
        output.has_video = video_.popFront(video_out);
      }
      if (!output.decision.should_hold_audio) {
        output.has_audio = audio_.popFront(audio_out);
      }
      return output;
    }

    if (video_ready) {
      output.has_video = video_.popFront(video_out);
    }
    if (audio_ready) {
      output.has_audio = audio_.popFront(audio_out);
    }
    return output;
  }

 private:
  buffer::VideoRingBuffer video_;
  buffer::AudioRingBuffer audio_;
  AVSyncController sync_;
};

}  // namespace safeview::sync
