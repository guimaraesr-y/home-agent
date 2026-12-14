#include "../firmware/home_agent/src/wake/wake_policy.h"
#include <cassert>
#include <stdint.h>
using home_agent::Observation;
using home_agent::WakePolicy;

int main() {
  WakePolicy p;
  p.setAuto(true);

  for (int i = 0; i < 3; ++i) {
    p.observe(Observation::Unreachable);
  }

  assert(p.due(0));
  p.attempted(0, false);
  assert(p.failures() == 1 && p.attempts() == 0 && !p.due(14999) && p.due(15000));
  p.attempted(15000, false);
  assert(!p.due(44999) && p.due(45000));
  p.attempted(45000, false);
  assert(!p.due(104999) && p.due(105000));
  p.attempted(105000, true);
  assert(p.failures() == 0 && p.attempts() == 1);
  p.observe(Observation::Unknown);
  assert(!p.due(200000));
  p.observe(Observation::Unreachable);
  p.observe(Observation::Unreachable);
  assert(!p.due(200000));
  p.observe(Observation::Unreachable);
  assert(p.due(200000));
  p.attempted(200000, true);
  p.observe(Observation::Reachable);
  p.observe(Observation::Unknown);
  p.observe(Observation::Reachable);
  p.observe(Observation::Reachable);
  assert(p.attempts() == 2);
  p.observe(Observation::Reachable);
  assert(p.attempts() == 0 && p.failures() == 0);
  p.setAuto(false);
  assert(!p.due(UINT32_MAX));
  p.setAuto(true);
  assert(!p.due(0));

  for (int i = 0; i < 3; ++i) {
    p.observe(Observation::Unreachable);
  }

  p.attempted(UINT32_MAX - 1000, false);
  assert(!p.due(13998) && p.due(13999));
}
