#pragma once

#include <Arduino.h>

constexpr int WL_CONNECTED = 3;
constexpr int WIFI_STA = 1;

struct FakeWiFi {
  bool connected = true;
  unsigned begins = 0;

  void mode(int) {}

  void setAutoReconnect(bool) {}

  void persistent(bool) {}

  void begin() {
    ++begins;
    fakeMillis += 10;
  }

  void begin(const char*, const char*) {
    begin();
  }

  IPAddress localIP() const {
    return IPAddress(192, 168, 1, 10);
  }

  int status() const {
    return connected ? WL_CONNECTED : 0;
  }
} WiFi;
