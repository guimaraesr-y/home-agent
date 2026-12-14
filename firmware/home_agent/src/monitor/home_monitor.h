#pragma once

#include <stdint.h>
#include <stddef.h>

namespace home_agent {

enum class HomeState {
  Unknown,
  Reachable,
  Unreachable,
  Invalid
};

inline const char* homeStateName(HomeState state) {
  switch (state) {
    case HomeState::Reachable:
      return "reachable";
    case HomeState::Unreachable:
      return "unreachable";
    case HomeState::Invalid:
      return "invalid_target";
    default:
      return "unknown";
  }
}

inline bool validMonitorId(const char* id) {
  if (!id || !*id) {
    return false;
  }

  size_t n = 0;

  for (; *id; ++id) {
    if (++n > 24 ||
        !((*id >= 'a' && *id <= 'z') || (*id >= '0' && *id <= '9') || *id == '-' || *id == '_')) {
      return false;
    }
  }

  return true;
}

inline bool validMonitorIp(uint32_t ip, uint32_t own, uint32_t mask) {
  return ip && (ip >> 24) > 0 && (ip >> 24) < 224 && (ip >> 24) != 127 && mask &&
         (ip & mask) == (own & mask) && ip != own && ip != (own & mask) &&
         ip != ((own & mask) | ~mask);
}

struct MonitorTarget {
  const char* id;
  const char* ip;
  uint16_t port;  // 0 = ICMP only; otherwise TCP only.
};

class HomeMonitor {
 public:
  static constexpr size_t slots = 5;
  static constexpr uint32_t interval = 10000;

  void reset(uint32_t now) {
    last_ = now;
    next_ = 0;

    for (auto& sample : samples_) {
      sample = Sample{};
    }
  }

  // Probe exactly one slot per interval. Slot zero is the gateway.
  int due(uint32_t now) {
    if (static_cast<uint32_t>(now - last_) < interval) {
      return -1;
    }

    last_ = now;
    const int slot = next_;
    next_ = (next_ + 1) % slots;
    return slot;
  }

  void record(size_t slot, HomeState state, uint32_t now) {
    if (slot < slots) {
      samples_[slot] = Sample{state, now, true};
    }
  }

  uint32_t age(size_t slot, uint32_t now) const {
    return slot < slots && samples_[slot].sampled ? static_cast<uint32_t>(now - samples_[slot].at)
                                                  : UINT32_MAX;
  }

  HomeState state(size_t slot, uint32_t now) const {
    return age(slot, now) < 180000 ? samples_[slot].state : HomeState::Unknown;
  }

 private:
  struct Sample {
    HomeState state;
    uint32_t at;
    bool sampled;
  };

  Sample samples_[slots] = {};
  uint32_t last_ = 0;
  size_t next_ = 0;
};

}  // namespace home_agent
