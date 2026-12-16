#include "../core/agent.h"

#include <EEPROM.h>

#include "../config/agent_config.h"
#include "mode_record.h"
#include "../wake/wol.h"

namespace home_agent {

void Agent::loadSettings() {
  bool mounted = store.begin();

  if (!mounted || !store.load(settings)) {
    // An unreadable record is not the same as a corrupt or missing record.
    // Do not overwrite saved settings with compiled defaults after a transient I/O error.
    storageFault = store.uncertain();
    IPAddress ip;

    if (ip.fromString(HOME_TARGET_IP)) {
      settings.ip = pack(ip);
    }

    if (!parseMac(HOME_TARGET_MAC, settings.mac)) {
      memset(settings.mac, 0, sizeof(settings.mac));
    }

    settings.port = HOME_TARGET_PORT;
    settings.alternate = HOME_TARGET_ALT_PORT;
    EEPROM.begin(sizeof(uint32_t));
    uint32_t raw = 0;
    EEPROM.get(0, raw);
    // Never resurrect a legacy auto setting if new records exist but are corrupted.
    settings.automatic =
        (!storageFault && !store.hasRecords() &&
         (decodeMode(raw) == StoredMode::Auto || (raw == 0xffffffffu && HOME_AUTO_DEFAULT)))
            ? 1
            : 0;
    if (mounted && !storageFault && validTarget(settings) && !store.save(settings)) {
      storageFault = true;
    }
  }

  monitorValid = validTarget(settings);
  policy.setAuto(mounted && !storageFault && store.persisted() && monitorValid &&
                 settings.automatic);
  if (mounted) {
    LittleFS.remove("/ota.pending");
    ota.begin();
  }
}

const char* Agent::persistSettings(Settings next, bool emergency) {
  if (!validTarget(next)) {
    return "invalid_target";
  }

  if (!emergency && configWritten && static_cast<uint32_t>(millis() - lastWrite) < 5000 &&
      !sameConfig(settings, next)) {
    return "configuration_rate_limited";
  }

  if (!store.save(next)) {
    storageFault = true;
    policy.setAuto(false);
    return "persistence_failed";
  }

  if (!sameConfig(settings, next)) {
    configWritten = true;
    lastWrite = millis();
  }

  settings = next;
  storageFault = false;
  monitorValid = true;
  return nullptr;
}

bool Agent::apply(Settings next, bool emergency) {
  const char* failure = persistSettings(next, emergency);

  if (!failure) {
    return true;
  }

  const int status = !strcmp(failure, "invalid_target")
                         ? 400
                         : (!strcmp(failure, "configuration_rate_limited") ? 429 : 503);
  error(status, failure);
  return false;
}

}  // namespace home_agent
