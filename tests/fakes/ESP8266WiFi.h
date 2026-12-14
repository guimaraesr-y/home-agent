#pragma once

constexpr int WL_CONNECTED = 3;

struct FakeWiFi {
  bool connected = true;

  int status() const {
    return connected ? WL_CONNECTED : 0;
  }
} WiFi;
