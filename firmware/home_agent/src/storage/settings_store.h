#pragma once

#include <LittleFS.h>
#include <flash_hal.h>
#include "settings_record.h"

namespace home_agent {

class SettingsStore {
 public:
  bool begin() {
    ready_ = false;
    active_ = -1;
    needsReload_ = true;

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
    if (!ready_ || !refresh() || active_ < 0) {
      return false;
    }

    out = current_;
    return true;
  }

  bool save(Settings next) {
    if (!ready_ || !validTarget(next)) {
      return false;
    }

    // A failed rename/readback may have committed a newer record on disk.
    // Reconcile both slots before any further write or no-op acknowledgement.
    if (needsReload_ && !refresh()) {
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
    // From here on, the durable state is uncertain until verified.
    needsReload_ = true;

    if (LittleFS.exists(path) && !LittleFS.remove(path)) {
      return false;
    }

    if (!LittleFS.rename("/settings.tmp", path)) {
      return false;
    }

    Settings check;

    if (read(slot, check) != ReadResult::Valid || memcmp(&next, &check, sizeof(next))) {
      return false;
    }

    current_ = check;
    active_ = slot;
    needsReload_ = false;
    return true;
  }

  bool hasRecords() const {
    return ready_ && (LittleFS.exists("/settings.a") || LittleFS.exists("/settings.b"));
  }

  bool ready() const {
    return ready_;
  }

  bool uncertain() const {
    return ready_ && needsReload_;
  }

  bool persisted() const {
    return ready_ && !needsReload_ && active_ >= 0;
  }

 private:
  enum class ReadResult {
    Missing,
    Invalid,
    IoError,
    Valid
  };

  ReadResult read(int slot, Settings& s) {
    const char* path = slot == 0 ? "/settings.a" : "/settings.b";

    if (!LittleFS.exists(path)) {
      return ReadResult::Missing;
    }

    File f = LittleFS.open(path, "r");

    if (!f) {
      return ReadResult::IoError;
    }

    if (f.size() != sizeof(s)) {
      return ReadResult::Invalid;
    }

    Settings candidate;

    if (f.read(reinterpret_cast<uint8_t*>(&candidate), sizeof(candidate)) != sizeof(candidate)) {
      return ReadResult::IoError;
    }

    if (!valid(candidate)) {
      return ReadResult::Invalid;
    }

    s = candidate;
    return ReadResult::Valid;
  }

  bool refresh() {
    Settings a;
    Settings b;
    a.magic = b.magic = 0;

    const ReadResult first = read(0, a);
    const ReadResult second = read(1, b);

    // Do not silently fall back to an older auto/manual setting on I/O errors.
    if (first == ReadResult::IoError || second == ReadResult::IoError) {
      needsReload_ = true;
      return false;
    }

    active_ = newest(a, b);

    if (active_ >= 0) {
      current_ = active_ == 0 ? a : b;
    }

    needsReload_ = false;
    return true;
  }

  bool ready_ = false;
  bool needsReload_ = true;
  int active_ = -1;
  Settings current_;
};
}  // namespace home_agent
