#include "../firmware/home_agent/src/storage/settings_record.h"
#include <cassert>
using home_agent::newest;
using home_agent::sameConfig;
using home_agent::seal;
using home_agent::Settings;
using home_agent::valid;

int main() {
  Settings a, b;
  assert(newest(a, b) == -1);
  a.ip = 0xc0a80364;
  a.mac[0] = 2;
  a.generation = 1;
  seal(a);
  assert(valid(a));
  const uint32_t own = 0xc0a8030a;
  const uint32_t mask = 0xffffff00;
  const uint32_t gateway = 0xc0a80301;
  assert(home_agent::validLocalTarget(a, own, mask, gateway));
  assert(!home_agent::validLocalTarget(a, own, 0, gateway));
  Settings foreign = a;
  const uint32_t invalidIps[] = {0, own, gateway, 0xc0a80300, 0xc0a803ff, 0xc0a80464};

  for (auto ip : invalidIps) {
    foreign.ip = ip;
    assert(!home_agent::validLocalTarget(foreign, own, mask, gateway));
  }

  assert(newest(a, b) == 0);
  b = a;
  b.generation = 2;
  b.automatic = 1;
  seal(b);
  assert(newest(a, b) == 1);
  auto corrupt = b;
  corrupt.mac[2] ^= 1;
  assert(!valid(corrupt));
  assert(newest(a, corrupt) == 0);
  a.generation = 0xffffffffu;
  seal(a);
  b.generation = 0;
  seal(b);
  assert(newest(a, b) == 1);
  auto invalid = b;
  invalid.ip = 0;
  seal(invalid);
  assert(!valid(invalid));
  assert(!sameConfig(a, b));
  b.automatic = 0;
  assert(sameConfig(a, b));
  // Simulate interruption at each byte of a new record: older valid slot survives.
  Settings erased;
  auto raw = reinterpret_cast<unsigned char*>(&erased);

  for (size_t i = 0; i < sizeof(erased); ++i) {
    raw[i] = 0xff;
  }

  b.generation = 1;
  seal(b);

  for (size_t n = 0; n < sizeof(b); ++n) {
    auto partial = erased;
    memcpy(reinterpret_cast<unsigned char*>(&partial), reinterpret_cast<const unsigned char*>(&b),
           n);
    assert(newest(a, partial) == 0 || valid(partial));
  }
}
