#pragma once

struct WiFiUDP {
  unsigned stops = 0;

  void stop() {
    ++stops;
  }
};
