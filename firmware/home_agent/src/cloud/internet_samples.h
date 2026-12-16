#pragma once
#include <stdint.h>
#include <stddef.h>

namespace home_agent {

// Bounded RAM-only evidence of failed external probes, not a continuous outage log.
class InternetSamples {
 public:
  static constexpr size_t capacity = 32;

  void add(uint32_t minute) {
    if (count_ && at(count_ - 1) == minute) {
      return;
    }

    if (count_ == capacity) {
      start_ = (start_ + 1) % capacity;
      --count_;
    }

    values_[(start_ + count_) % capacity] = minute;
    ++count_;
  }

  size_t count() const {
    return count_;
  }

  uint32_t at(size_t index) const {
    return index < count_ ? values_[(start_ + index) % capacity] : 0;
  }

  void clear() {
    start_ = 0;
    count_ = 0;
  }

 private:
  uint32_t values_[capacity] = {};
  size_t start_ = 0;
  size_t count_ = 0;
};
}  // namespace home_agent
