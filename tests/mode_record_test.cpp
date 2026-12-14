#include "../firmware/home_agent/src/storage/mode_record.h"
#include <cassert>

int main() {
  using home_agent::decodeMode;
  using home_agent::encodeMode;
  using home_agent::StoredMode;
  assert(decodeMode(encodeMode(false)) == StoredMode::Manual);
  assert(decodeMode(encodeMode(true)) == StoredMode::Auto);
  assert(decodeMode(0xffffffffu) == StoredMode::Invalid);
  assert(decodeMode(0) == StoredMode::Invalid);

  for (unsigned bit = 0; bit < 32; ++bit) {
    assert(decodeMode(encodeMode(true) ^ (static_cast<uint32_t>(1) << bit)) == StoredMode::Invalid);
    assert(decodeMode(encodeMode(false) ^ (static_cast<uint32_t>(1) << bit)) ==
           StoredMode::Invalid);
  }
}
