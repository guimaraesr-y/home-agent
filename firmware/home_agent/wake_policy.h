#pragma once

#include <stdint.h>

namespace home_agent {

enum class Observation : uint8_t {
  Unknown,
  Unreachable,
  Reachable
};

class WakePolicy {
 public:
  static constexpr uint8_t missesRequired = 3;
  static constexpr uint8_t successesRequired = 3;

  static uint32_t interval(uint32_t attempts) {
    return attempts <= 1   ? 60000
           : attempts == 2 ? 120000
           : attempts == 3 ? 300000
           : attempts == 4 ? 600000
                           : 900000;
  }

  void setAuto(bool value) {
    if (enabled_ != value) {
      enabled_ = value;
      reset();
    }
  }

  void reset() {
    misses_ = successes_ = 0;
    sent_ = failed_ = 0;
    waiting_ = false;
    lastObservation_ = Observation::Unknown;
  }

  void observe(Observation value) {
    lastObservation_ = value;

    if (value == Observation::Unknown) {
      misses_ = successes_ = 0;
      return;
    }

    if (value == Observation::Reachable) {
      misses_ = 0;

      if (successes_ < successesRequired) {
        ++successes_;
      }

      if (successes_ >= successesRequired) {
        sent_ = failed_ = 0;
        waiting_ = false;
      }
    } else {
      successes_ = 0;

      if (misses_ < missesRequired) {
        ++misses_;
      }
    }
  }

  bool due(uint32_t now) const {
    return enabled_ && misses_ >= missesRequired &&
           (!waiting_ || static_cast<uint32_t>(now - last_) >= delay_);
  }

  void attempted(uint32_t now, bool sent) {
    waiting_ = true;
    last_ = now;

    if (sent) {
      if (sent_ < 0xffffffffu) {
        ++sent_;
      }

      failed_ = 0;
      delay_ = interval(sent_);
    } else {
      if (failed_ < 0xffffffffu) {
        ++failed_;
      }

      delay_ = failed_ == 1 ? 15000 : failed_ == 2 ? 30000 : 60000;
    }
  }

  bool enabled() const {
    return enabled_;
  }

  uint32_t attempts() const {
    return sent_;
  }

  uint32_t failures() const {
    return failed_;
  }

  uint32_t remaining(uint32_t now) const {
    if (!waiting_) {
      return 0;
    }

    uint32_t elapsed = now - last_;
    return elapsed >= delay_ ? 0 : delay_ - elapsed;
  }

  const char* state(uint32_t now) const {
    if (!enabled_) {
      return "manual";
    }

    if (lastObservation_ == Observation::Unknown) {
      return "unknown";
    }

    if (lastObservation_ == Observation::Reachable) {
      return successes_ >= successesRequired ? "online" : "recovering";
    }

    if (misses_ < missesRequired) {
      return "suspect";
    }

    if (remaining(now)) {
      return "backoff";
    }

    return "unreachable";
  }

 private:
  bool enabled_ = false;
  bool waiting_ = false;

  uint8_t misses_ = 0;
  uint8_t successes_ = 0;

  uint32_t sent_ = 0;
  uint32_t failed_ = 0;
  uint32_t last_ = 0;
  uint32_t delay_ = 0;
  Observation lastObservation_ = Observation::Unknown;
};
}  // namespace home_agent
