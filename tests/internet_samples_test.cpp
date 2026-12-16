#include "../firmware/home_agent/src/cloud/internet_samples.h"
#include <cassert>

int main() {
  home_agent::InternetSamples s;
  assert(s.count() == 0 && s.at(0) == 0);
  s.add(1);
  s.add(1);
  assert(s.count() == 1 && s.at(0) == 1);

  for (uint32_t i = 2; i <= 40; ++i) {
    s.add(i);
  }

  assert(s.count() == 32 && s.at(0) == 9 && s.at(31) == 40);
  s.clear();
  assert(!s.count() && !s.at(31));
  s.add(100);
  assert(s.at(0) == 100);
}
