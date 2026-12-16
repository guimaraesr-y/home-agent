#pragma once
#include <stdint.h>

namespace home_agent {

// ESP8266 SDK rst_reason values; unknown future values fail closed.
inline const char* resetReasonName(uint32_t reason) {
  switch (reason) {
    case 0:
      return "power_on";
    case 1:
      return "hardware_watchdog";
    case 2:
      return "exception";
    case 3:
      return "software_watchdog";
    case 4:
      return "software_restart";
    case 5:
      return "deep_sleep";
    case 6:
      return "external_reset";
    default:
      return "unknown";
  }
}
}  // namespace home_agent
