#include "../firmware/home_agent/src/monitor/icmp_probe.h"
#include <cassert>

void checkClean() {
  assert(lwip.liveBuffers == 0 && lwip.livePcb == 0);
}

int main() {
  home_agent::IcmpProbe probe;
  IPAddress target(192, 168, 1, 2);
  assert(probe.ping(target));
  checkClean();

  WiFi.connected = false;
  assert(!probe.ping(target));
  WiFi.connected = true;
  lwip.noPcb = true;
  assert(!probe.ping(target));
  lwip.noPcb = false;
  lwip.noBuffer = true;
  assert(!probe.ping(target));
  lwip.noBuffer = false;
  lwip.failTake = true;
  assert(!probe.ping(target));
  lwip.failTake = false;
  lwip.failSend = true;
  assert(!probe.ping(target));
  lwip.failSend = false;
  checkClean();

  const Reply invalid[] = {
      Reply::None,      Reply::WrongSource, Reply::Empty,     Reply::NotIPv4, Reply::ShortHeader,
      Reply::ShortEcho, Reply::WrongType,   Reply::WrongCode, Reply::WrongId, Reply::WrongSequence};
  for (auto r : invalid) {
    lwip.reply = r;
    const uint32_t start = fakeMillis;
    assert(!probe.ping(target, 10));
    assert(fakeMillis - start == 10);
    checkClean();
  }

  lwip.reply = Reply::Good;
  assert(probe.ping(target));
  checkClean();
}
