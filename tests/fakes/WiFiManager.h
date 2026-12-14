#pragma once

#include <Arduino.h>

struct WiFiManager {
  bool active = false;
  bool finishOnProcess = false;
  unsigned starts = 0;
  unsigned stops = 0;

  void startConfigPortal(const char*, const char*) {
    ++starts;
    active = true;
    fakeMillis += 20;
  }

  bool getConfigPortalActive() const {
    return active;
  }

  void process() {
    fakeMillis += 5;

    if (finishOnProcess) {
      active = false;
    }
  }

  void stopConfigPortal() {
    ++stops;
    active = false;
  }
};
