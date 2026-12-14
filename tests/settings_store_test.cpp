#include "../firmware/home_agent/src/storage/settings_store.h"
#include <cassert>
using home_agent::Settings;
using home_agent::SettingsStore;

int main() {
  Settings s;
  s.ip = 0xc0a80364;
  s.mac[0] = 2;
  SettingsStore first;
  assert(first.begin());
  assert(!first.load(s));
  assert(first.save(s));
  SettingsStore reboot;
  Settings got;
  assert(reboot.begin() && reboot.load(got));
  assert(!got.automatic);
  auto next = got;
  next.automatic = 1;
  assert(reboot.save(next));
  SettingsStore afterAuto;
  assert(afterAuto.begin() && afterAuto.load(got));
  assert(got.automatic);
  auto writes = LittleFS.writes;
  assert(afterAuto.save(got));
  assert(LittleFS.writes == writes);
  next = got;
  next.automatic = 0;
  LittleFS.failWrite = true;
  assert(!afterAuto.save(next));
  LittleFS.failWrite = false;
  SettingsStore cut1;
  assert(cut1.begin() && cut1.load(got));
  assert(got.automatic);
  LittleFS.failRename = true;
  assert(!cut1.save(next));
  LittleFS.failRename = false;
  SettingsStore cut2;
  assert(cut2.begin() && cut2.load(got));
  assert(got.automatic);
  assert(cut2.save(next));
  SettingsStore afterManual;
  assert(afterManual.begin() && afterManual.load(got));
  assert(!got.automatic);
  // Corrupt latest record, recover the older valid generation.
  for (auto& item : LittleFS.files) {
    if (item.first == "/settings.a") {
      item.second[0] ^= 1;
    }
  }

  SettingsStore fallback;
  assert(fallback.begin() && fallback.load(got));
  assert(got.automatic);
}
