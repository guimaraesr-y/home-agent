#pragma once

#include <LittleFS.h>

uint32_t fakeMillis = 0;

inline uint32_t millis() {
  return fakeMillis;
}

inline void delay(uint32_t amount) {
  fakeMillis += amount;
}

class IPAddress {
 public:
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) : bytes_{a, b, c, d} {}

  uint8_t operator[](size_t index) const {
    return bytes_[index];
  }

 private:
  uint8_t bytes_[4];
};
