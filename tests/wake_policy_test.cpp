#include "../firmware/home_agent/wake_policy.h"
#include <cassert>
int main() {
  home_agent::WakePolicy p;
  for(int i=0;i<3;++i) p.observe(false);
  assert(!p.due(0));
  p.setAuto(true);
  p.observe(false); p.observe(false); assert(!p.due(0));
  p.unknown(); p.observe(false); assert(!p.due(0));
  p.observe(false); p.observe(false); assert(p.due(0));
  p.attempted(0); assert(!p.due(59999)); assert(p.due(60000));
  p.attempted(60000); assert(p.due(120000)); p.attempted(120000);
  assert(!p.due(240000)); p.observe(true); assert(p.attempts()==0);
  p.observe(false); p.observe(false); p.observe(false); assert(p.due(0xfffffff0u));
  p.attempted(0xfffffff0u); assert(!p.due(10)); assert(p.due(60000));
  p.setAuto(false); assert(!p.due(120000));
}
