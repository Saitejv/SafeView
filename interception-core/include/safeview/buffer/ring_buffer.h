#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>

namespace safeview::buffer {

template <typename T>
class RingBuffer {
 public:
  explicit RingBuffer(size_t capacity = 0) : capacity_(capacity) {}

  void setCapacity(size_t capacity) {
    capacity_ = capacity;
    while (queue_.size() > capacity_) {
      queue_.pop_front();
    }
  }

  size_t capacity() const { return capacity_; }
  size_t size() const { return queue_.size(); }
  bool empty() const { return queue_.empty(); }

  void push(const T& item) {
    if (capacity_ == 0) {
      return;
    }
    if (queue_.size() >= capacity_) {
      queue_.pop_front();
    }
    queue_.push_back(item);
  }

  bool pop(T* out) {
    if (queue_.empty()) {
      return false;
    }
    if (out) {
      *out = queue_.front();
    }
    queue_.pop_front();
    return true;
  }

  const T* peek() const {
    if (queue_.empty()) {
      return nullptr;
    }
    return &queue_.front();
  }

  void clear() { queue_.clear(); }

 private:
  size_t capacity_ = 0;
  std::deque<T> queue_;
};

}  // namespace safeview::buffer
