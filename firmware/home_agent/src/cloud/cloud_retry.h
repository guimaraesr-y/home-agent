#pragma once

#include <stdint.h>

namespace home_agent {

class CloudRetry {
 public:
  bool due(uint32_t now) const {
    return static_cast<uint32_t>(now - last_) >= interval_;
  }

  void completed(uint32_t now, bool success) {
    last_ = now;

    if (success) {
      interval_ = 30000;
      return;
    }

    interval_ = interval_ >= 150000 ? 300000 : interval_ * 2;
  }

 private:
  uint32_t last_ = 0;
  uint32_t interval_ = 30000;
};

}  // namespace home_agent
