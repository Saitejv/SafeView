#pragma once

#include <cstdint>

#include "safeview/buffer/ring_buffer.h"

namespace safeview::buffer {

struct VideoFrame {
  uint64_t timestamp_ns = 0;
  uint32_t width = 0;
  uint32_t height = 0;
  const uint8_t* data = nullptr;
  uint32_t stride = 0;
};

class VideoRingBuffer {
 public:
  VideoRingBuffer(size_t capacity = 0, uint64_t latency_ns = 100000000ULL)
      : frames_(capacity), latency_ns_(latency_ns) {}

  void setCapacity(size_t capacity) { frames_.setCapacity(capacity); }
  void setLatency(uint64_t latency_ns) { latency_ns_ = latency_ns; }

  void push(const VideoFrame& frame) { frames_.push(frame); }

  bool popReady(uint64_t now_ns, VideoFrame* out) {
    const VideoFrame* front = frames_.peek();
    if (!front) {
      return false;
    }
    if (now_ns < front->timestamp_ns + latency_ns_) {
      return false;
    }
    return frames_.pop(out);
  }

  const VideoFrame* peekReady(uint64_t now_ns) const {
    const VideoFrame* front = frames_.peek();
    if (!front) {
      return nullptr;
    }
    if (now_ns < front->timestamp_ns + latency_ns_) {
      return nullptr;
    }
    return front;
  }

  bool popFront(VideoFrame* out) { return frames_.pop(out); }

  size_t size() const { return frames_.size(); }

 private:
  RingBuffer<VideoFrame> frames_;
  uint64_t latency_ns_ = 100000000ULL;
};

}  // namespace safeview::buffer
