#pragma once

#include <stdint.h>
#include <stddef.h>

namespace home_agent {

constexpr size_t kPacketSize = 102;

inline int hexDigit(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }

  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }

  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }

  return -1;
}

inline bool parseMac(const char* text, uint8_t (&mac)[6]) {
  if (!text) {
    return false;
  }

  uint8_t parsed[6] = {};
  bool nonzero = false;

  for (size_t i = 0; i < 6; ++i) {
    if (!*text) {
      return false;
    }

    int hi = hexDigit(*text++);

    if (!*text) {
      return false;
    }

    int lo = hexDigit(*text++);

    if (hi < 0 || lo < 0) {
      return false;
    }

    parsed[i] = static_cast<uint8_t>(hi * 16 + lo);
    nonzero = nonzero || parsed[i] != 0;

    if (i < 5 && *text++ != ':') {
      return false;
    }
  }

  if (*text != '\0' || !nonzero || (parsed[0] & 1)) {
    return false;
  }

  for (size_t i = 0; i < 6; ++i) {
    mac[i] = parsed[i];
  }

  return true;
}

inline void magicPacket(const uint8_t (&mac)[6], uint8_t (&packet)[kPacketSize]) {
  for (size_t i = 0; i < 6; ++i) {
    packet[i] = 0xff;
  }

  for (size_t i = 6; i < kPacketSize; ++i) {
    packet[i] = mac[(i - 6) % 6];
  }
}
}  // namespace home_agent
