#pragma once
#include <stdint.h>
namespace home_agent {
class WakePolicy {
 public:
  static constexpr uint8_t maxAttempts = 3;
  static constexpr uint8_t missesRequired = 3;
  static constexpr uint32_t retryMs = 60000;
  void setAuto(bool value) {
    if (enabled_ != value) { enabled_ = value; misses_ = 0; attempts_ = 0; }
  }
  void observe(bool online) {
    if (online) { misses_ = 0; attempts_ = 0; }
    else if (misses_ < missesRequired) ++misses_;
  }
  void unknown() { misses_ = 0; }
  bool due(uint32_t now) const {
    return enabled_ && misses_ >= missesRequired && attempts_ < maxAttempts &&
      (attempts_ == 0 || uint32_t(now - last_) >= retryMs);
  }
  void attempted(uint32_t now) { if (attempts_ < maxAttempts) ++attempts_; last_ = now; }
  bool enabled() const { return enabled_; }
  uint8_t attempts() const { return attempts_; }
 private:
  bool enabled_ = false;
  uint8_t misses_ = 0, attempts_ = 0;
  uint32_t last_ = 0;
};
}
