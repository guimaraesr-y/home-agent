#pragma once

#include <LittleFS.h>
#include <flash_hal.h>
#include "settings_record.h"

namespace home_agent {

class SettingsStore {
 public:
  bool begin() {
    LittleFSConfig cfg;
    cfg.setAutoFormat(false);
    LittleFS.setConfig(cfg);

    if (!LittleFS.begin()) {
      // Format only an entirely erased filesystem partition, never unknown data.
      uint32_t start = FS_PHYS_ADDR;
      uint32_t end = start + FS_PHYS_SIZE;
      uint32_t buf[128];

      if (end <= start || end - start < 4096 || end > ESP.getFlashChipRealSize()) {
        return false;
      }

      for (uint32_t p = start; p < end; p += sizeof(buf)) {
        if (!ESP.flashRead(p, buf, sizeof(buf))) {
          return false;
        }

        for (auto v : buf) {
          if (v != 0xffffffffu) {
            return false;
          }
        }

        yield();
      }

      if (!LittleFS.format() || !LittleFS.begin()) {
        return false;
      }
    }

    ready_ = true;
    return true;
  }

  bool load(Settings& out) {
    Settings a;
    Settings b;
    a.magic = b.magic = 0;
    read(0, a);
    read(1, b);
    active_ = newest(a, b);

    if (active_ < 0) {
      return false;
    }

    out = active_ == 0 ? a : b;
    current_ = out;
    return true;
  }

  bool save(Settings next) {
    if (!ready_ || !validTarget(next)) {
      return false;
    }

    if (active_ >= 0 && sameConfig(next, current_)) {
      return true;
    }

    next.generation = active_ < 0 ? 1 : current_.generation + 1;
    seal(next);

    int slot = active_ == 0 ? 1 : 0;
    const char* path = slot == 0 ? "/settings.a" : "/settings.b";

    LittleFS.remove("/settings.tmp");
    File f = LittleFS.open("/settings.tmp", "w");

    if (!f) {
      return false;
    }

    bool ok = f.write(reinterpret_cast<const uint8_t*>(&next), sizeof(next)) == sizeof(next);
    f.flush();
    f.close();

    if (!ok) {
      return false;
    }
    // Only overwrite the inactive slot. The active copy remains untouched.
    if (LittleFS.exists(path) && !LittleFS.remove(path)) {
      return false;
    }

    if (!LittleFS.rename("/settings.tmp", path)) {
      return false;
    }

    Settings check;

    if (!read(slot, check) || !valid(check) || memcmp(&next, &check, sizeof(next))) {
      return false;
    }

    current_ = check;
    active_ = slot;
    return true;
  }

  bool hasRecords() const {
    return ready_ && (LittleFS.exists("/settings.a") || LittleFS.exists("/settings.b"));
  }

  bool ready() const {
    return ready_;
  }

  bool persisted() const {
    return active_ >= 0;
  }

 private:
  bool read(int slot, Settings& s) {
    File f = LittleFS.open(slot == 0 ? "/settings.a" : "/settings.b", "r");

    if (!f || f.size() != sizeof(s)) {
      return false;
    }

    return f.read(reinterpret_cast<uint8_t*>(&s), sizeof(s)) == sizeof(s);
  }

  bool ready_ = false;
  int active_ = -1;
  Settings current_;
};
}  // namespace home_agent
