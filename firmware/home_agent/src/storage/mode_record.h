#pragma once

#include <stdint.h>

namespace home_agent {

// A missing or damaged record must not silently enable automatic wake.
enum class StoredMode : uint8_t {
  Invalid,
  Manual,
  Auto
};

inline uint32_t encodeMode(bool automatic) {
  return automatic ? 0x484101feu : 0x484100ffu;
}

inline StoredMode decodeMode(uint32_t value) {
  if (value == encodeMode(true)) {
    return StoredMode::Auto;
  }

  if (value == encodeMode(false)) {
    return StoredMode::Manual;
  }

  return StoredMode::Invalid;
}
}  // namespace home_agent
