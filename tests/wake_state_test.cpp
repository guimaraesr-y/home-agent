#include "../firmware/home_agent/src/wake/wake_policy.h"
#include <cassert>
#include <cstring>
using home_agent::Observation;
using home_agent::WakePolicy;

int main() {
  WakePolicy p;
  assert(!strcmp(p.state(0), "manual"));
  p.setAuto(true);
  assert(p.enabled() && !strcmp(p.state(0), "unknown"));
  assert(p.remaining(0) == 0);
  p.observe(Observation::Unreachable);
  assert(!strcmp(p.state(0), "suspect"));
  p.observe(Observation::Unreachable);
  p.observe(Observation::Unreachable);
  assert(!strcmp(p.state(0), "unreachable"));
  p.attempted(0, true);
  assert(!strcmp(p.state(0), "backoff"));
  assert(p.remaining(1) == 59999);
  assert(!strcmp(p.state(60000), "unreachable"));
  p.setAuto(true);
  assert(p.attempts() == 1);
  p.observe(Observation::Reachable);
  assert(!strcmp(p.state(0), "recovering"));
  p.observe(Observation::Reachable);
  p.observe(Observation::Reachable);
  p.observe(Observation::Reachable);
  assert(!strcmp(p.state(0), "online"));
  assert(p.attempts() == 0);
}
