#include "../firmware/home_agent/src/monitor/home_monitor.h"
#include <cassert>
#include <cstring>
#include <initializer_list>

using home_agent::HomeMonitor;
using home_agent::HomeState;
using home_agent::homeStateName;
using home_agent::validMonitorId;
using home_agent::validMonitorIp;

int main() {
  HomeMonitor m;
  m.reset(0);
  assert(m.state(0, 0) == HomeState::Unknown);
  assert(m.age(0, 0) == UINT32_MAX);
  assert(m.due(9999) == -1);

  for (int i = 0; i < 6; ++i) {
    uint32_t now = (i + 1) * 10000;
    assert(m.due(now) == i % 5);
    assert(m.due(now) == -1);
  }

  m.record(0, HomeState::Reachable, 60000);
  assert(m.state(0, 60001) == HomeState::Reachable);
  assert(m.age(0, 60001) == 1);
  assert(m.state(0, 240000) == HomeState::Unknown);
  m.record(5, HomeState::Invalid, 100);
  assert(m.state(5, 100) == HomeState::Unknown);
  m.reset(UINT32_MAX - 5000);
  assert(m.due(4998) == -1);
  assert(m.due(4999) == 0);
  m.record(0, HomeState::Unreachable, UINT32_MAX - 5);
  assert(m.age(0, 4) == 10);
  assert(!strcmp(homeStateName(HomeState::Unreachable), "unreachable"));
  assert(!strcmp(homeStateName(HomeState::Reachable), "reachable"));
  assert(!strcmp(homeStateName(HomeState::Invalid), "invalid_target"));
  assert(!strcmp(homeStateName(HomeState::Unknown), "unknown"));
  assert(validMonitorId("nas-1_test"));
  assert(!validMonitorId(nullptr) && !validMonitorId("") && !validMonitorId("UPPER") &&
         !validMonitorId("quote\""));
  assert(!validMonitorId("1234567890123456789012345"));
  const uint32_t own = 0xc0a80101, mask = 0xffffff00;
  assert(validMonitorIp(0xc0a80102, own, mask));

  for (auto ip : {0u, own, 0xc0a80100u, 0xc0a801ffu, 0xc0a80202u, 0xe0000001u, 0x7f000001u}) {
    assert(!validMonitorIp(ip, own, mask));
  }

  assert(!validMonitorIp(0xc0a80102, own, 0));
}
