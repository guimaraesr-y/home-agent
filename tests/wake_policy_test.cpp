#include "../firmware/home_agent/src/wake/wake_policy.h"
#include <cassert>
using home_agent::Observation;
using home_agent::WakePolicy;

void misses(WakePolicy& p) {
  for (int i = 0; i < 3; ++i) {
    p.observe(Observation::Unreachable);
  }
}

int main() {
  WakePolicy p;
  misses(p);
  assert(!p.due(0));
  p.setAuto(true);
  p.observe(Observation::Unreachable);
  p.observe(Observation::Unknown);
  p.observe(Observation::Unreachable);
  assert(!p.due(0));
  misses(p);
  assert(p.due(45000));
  p.attempted(45000, true);
  assert(!p.due(104999));
  assert(p.due(105000));
  p.attempted(105000, true);
  assert(p.due(225000));
  p.attempted(225000, true);
  assert(p.due(525000));
  p.attempted(525000, false);
  assert(p.attempts() == 3 && p.failures() == 1);
  assert(!p.due(539999));
  assert(p.due(540000));
  p.attempted(540000, true);
  assert(p.due(1140000));
  p.attempted(1140000, true);
  assert(p.due(86400000));
  p.observe(Observation::Unknown);
  assert(!p.due(86400000));
  misses(p);
  assert(p.due(86445000));
  p.observe(Observation::Reachable);
  misses(p);
  assert(p.attempts() == 5);

  for (int i = 0; i < 3; ++i) {
    p.observe(Observation::Reachable);
  }

  assert(p.attempts() == 0);
  misses(p);
  assert(p.due(0xfffffff0u));
  p.attempted(0xfffffff0u, true);
  assert(!p.due(10));
  assert(p.due(60000));
  p.setAuto(false);
  assert(!p.due(120000));
}
