#include "../firmware/home_agent/src/cloud/boot_reason.h"
#include <cassert>
#include <cstring>

int main() {
  using home_agent::resetReasonName;
  assert(!strcmp(resetReasonName(0), "power_on"));
  assert(!strcmp(resetReasonName(1), "hardware_watchdog"));
  assert(!strcmp(resetReasonName(2), "exception"));
  assert(!strcmp(resetReasonName(3), "software_watchdog"));
  assert(!strcmp(resetReasonName(4), "software_restart"));
  assert(!strcmp(resetReasonName(5), "deep_sleep"));
  assert(!strcmp(resetReasonName(6), "external_reset"));
  assert(!strcmp(resetReasonName(7), "unknown"));
}
