#pragma once

#include <cstdint>
#include <vector>

#include "safeview/buffer/ring_buffer.h"

namespace safeview::buffer {

struct AudioBuffer {
  uint64_t timestamp_ns = 0;
  uint32_t sample_rate = 0;
  uint32_t channels = 0;
  std::vector<float> interleaved;
};

class AudioRingBuffer {
 public:
  AudioRingBuffer(size_t capacity = 0, uint64_t latency_ns = 100000000ULL)
      : buffers_(capacity), latency_ns_(latency_ns) {}

  void setCapacity(size_t capacity) { buffers_.setCapacity(capacity); }
  void setLatency(uint64_t latency_ns) { latency_ns_ = latency_ns; }

  void push(AudioBuffer buffer) { buffers_.push(std::move(buffer)); }

  bool popReady(uint64_t now_ns, AudioBuffer* out) {
    const AudioBuffer* front = buffers_.peek();
    if (!front) {
      return false;
    }
    if (now_ns < front->timestamp_ns + latency_ns_) {
      return false;
    }
    return buffers_.pop(out);
  }

  const AudioBuffer* peekReady(uint64_t now_ns) const {
    const AudioBuffer* front = buffers_.peek();
    if (!front) {
      return nullptr;
    }
    if (now_ns < front->timestamp_ns + latency_ns_) {
      return nullptr;
    }
    return front;
  }

  bool popFront(AudioBuffer* out) { return buffers_.pop(out); }

  size_t size() const { return buffers_.size(); }

 private:
  RingBuffer<AudioBuffer> buffers_;
  uint64_t latency_ns_ = 100000000ULL;
};

}  // namespace safeview::buffer
