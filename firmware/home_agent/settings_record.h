#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace home_agent {

struct Settings {
  uint32_t magic = 0x48410301u;
  uint32_t generation = 0;

  uint32_t ip = 0;
  uint16_t port = 445;
  uint16_t alternate = 0;
  uint8_t mac[6] = {};

  uint8_t automatic = 0;
  uint8_t reserved = 0;
  uint32_t crc = 0;
};

static_assert(sizeof(Settings) == 28, "Settings layout changed");

inline uint32_t crc32(const void* data, size_t n) {
  auto p = static_cast<const uint8_t*>(data);
  uint32_t c = 0xffffffffu;

  while (n--) {
    c ^= *p++;

    for (int i = 0; i < 8; ++i) {
      c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
    }
  }

  return ~c;
}

inline bool validTarget(const Settings& s) {
  bool nonzero = false;

  for (auto b : s.mac) {
    nonzero |= b != 0;
  }

  return s.ip != 0 && s.ip != 0xffffffffu && (s.ip >> 24) > 0 && (s.ip >> 24) < 224 &&
         (s.ip >> 24) != 127 && s.port != 0 && nonzero && !(s.mac[0] & 1) && s.automatic <= 1 &&
         s.reserved == 0;
}

// The configured target must belong to the currently connected LAN.
inline bool validLocalTarget(const Settings& s, uint32_t own, uint32_t mask, uint32_t gateway) {
  return validTarget(s) && mask && ((own & mask) == (s.ip & mask)) && s.ip != own &&
         s.ip != (own & mask) && s.ip != ((own & mask) | ~mask) && s.ip != gateway;
}

inline void seal(Settings& s) {
  s.crc = crc32(&s, offsetof(Settings, crc));
}

inline bool valid(const Settings& s) {
  return s.magic == 0x48410301u && validTarget(s) && s.crc == crc32(&s, offsetof(Settings, crc));
}

inline int newest(const Settings& a, const Settings& b) {
  const bool av = valid(a);
  const bool bv = valid(b);

  if (!av && !bv) {
    return -1;
  }

  if (!av) {
    return 1;
  }

  if (!bv) {
    return 0;
  }

  uint32_t d = b.generation - a.generation;
  return d && d < 0x80000000u ? 1 : 0;
}

inline bool sameConfig(const Settings& a, const Settings& b) {
  return a.ip == b.ip && a.port == b.port && a.alternate == b.alternate &&
         a.automatic == b.automatic && !memcmp(a.mac, b.mac, 6);
}
}  // namespace home_agent
