#define HOME_AGENT_HOST_TEST 1
#include "../firmware/home_agent/src/ota/ota.h"
#include <cassert>

int main() {
  home_agent::Ota ota;
  ota.begin();
  assert(!ota.enabled());
  HTTPUpload u;
  ota.upload(u, true, true);
  assert(!ota.busy());
  assert(!ota.finish(true));
  assert(Update.begins == 0);
}
