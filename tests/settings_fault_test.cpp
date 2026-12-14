#include "../firmware/home_agent/settings_store.h"
#include <cassert>
using home_agent::Settings;
using home_agent::SettingsStore;

int main() {
  Settings target;
  target.ip = 0xc0a80364;
  target.mac[0] = 2;
  SettingsStore notReady;
  assert(!notReady.ready() && !notReady.hasRecords() && !notReady.persisted());
  assert(!notReady.save(target));

  LittleFS.failMount = true;
  ESP.flashSize = 0x200000u;
  SettingsStore wrongSize;
  assert(!wrongSize.begin());
  ESP.flashSize = 0x400000u;
  ESP.failRead = true;
  SettingsStore readFailed;
  assert(!readFailed.begin());
  ESP.failRead = false;
  ESP.erased = false;
  SettingsStore unknownFlash;
  assert(!unknownFlash.begin());
  assert(LittleFS.formats == 0);
  ESP.erased = true;
  LittleFS.failFormat = true;
  SettingsStore formatFailed;
  assert(!formatFailed.begin());
  LittleFS.failFormat = false;
  SettingsStore initialized;
  assert(initialized.begin() && initialized.ready());
  assert(LittleFS.formats == 2);
  assert(!initialized.hasRecords());
  Settings invalid;
  assert(!initialized.save(invalid));
  LittleFS.failOpenWrite = true;
  assert(!initialized.save(target));
  LittleFS.failOpenWrite = false;
  assert(initialized.save(target) && initialized.hasRecords());
  target.automatic = 1;
  assert(initialized.save(target));
  target.automatic = 0;
  LittleFS.failRemove = true;
  assert(!initialized.save(target));
  LittleFS.failRemove = false;
  LittleFS.failOpenRead = true;
  assert(!initialized.save(target));
  LittleFS.failOpenRead = false;
  SettingsStore reload;
  Settings got;
  assert(reload.begin() && reload.load(got));
  // A successful rename followed by failed readback can leave a valid new record.
  assert(got.automatic == 0);
  LittleFS.files["/settings.a"].resize(3);
  LittleFS.files["/settings.b"].resize(3);
  assert(!reload.load(got));
}
