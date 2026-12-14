#include "../firmware/home_agent/mode_record.h"
#include <cassert>
int main() {
  using namespace home_agent;
  assert(decodeMode(encodeMode(false)) == StoredMode::Manual);
  assert(decodeMode(encodeMode(true)) == StoredMode::Auto);
  assert(decodeMode(0xffffffffu) == StoredMode::Invalid);
  assert(decodeMode(0) == StoredMode::Invalid);
  for (unsigned bit=0; bit<32; ++bit) {
    assert(decodeMode(encodeMode(true) ^ (uint32_t(1)<<bit)) == StoredMode::Invalid);
    assert(decodeMode(encodeMode(false) ^ (uint32_t(1)<<bit)) == StoredMode::Invalid);
  }
}
