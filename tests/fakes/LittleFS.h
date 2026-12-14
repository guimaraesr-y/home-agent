#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <string>
#include <vector>
#include <map>

struct LittleFSConfig {
  void setAutoFormat(bool) {}
};

struct FakeESP {
  uint32_t flashSize = 0x400000u;
  bool failRead = false, erased = true;

  uint32_t getChipId() {
    return 0x00e4aea0;
  }

  uint32_t getFlashChipRealSize() {
    return flashSize;
  }

  bool flashRead(uint32_t, uint32_t* p, size_t n) {
    if (failRead) {
      return false;
    }

    memset(p, erased ? 255 : 0, n);
    return true;
  }
} ESP;

inline void yield() {}
struct FakeFS;

struct File {
  FakeFS* fs = nullptr;
  std::string path;
  bool opened = false;

  explicit operator bool() const {
    return opened;
  }

  size_t size() const;
  size_t read(uint8_t* dest, size_t len);
  size_t write(const uint8_t* data, size_t len);

  void flush() {}

  void close() {
    opened = false;
  }
};

struct FakeFS {
  std::map<std::string, std::vector<uint8_t>> files;
  bool failWrite = false, failRename = false, failRemove = false;
  unsigned writes = 0, formats = 0;
  bool failMount = false, failFormat = false, failOpenRead = false, failOpenWrite = false;
  bool shortRead = false;
  bool failReadAfterRename = false;

  void setConfig(LittleFSConfig) {}

  bool begin() {
    return !failMount;
  }

  bool format() {
    ++formats;

    if (failFormat) {
      return false;
    }

    failMount = false;
    files.clear();
    return true;
  }

  bool exists(const char* p) {
    return files.count(p);
  }

  bool remove(const char* p) {
    if (failRemove) {
      return false;
    }

    return files.erase(p) > 0;
  }

  bool rename(const char* from, const char* to) {
    if (failRename || !exists(from)) {
      return false;
    }

    files[to] = files[from];
    files.erase(from);

    if (failReadAfterRename) {
      failOpenRead = true;
    }

    return true;
  }

  File open(const char* p, const char* mode) {
    File f;

    if ((mode[0] == 'w' && failOpenWrite) || (mode[0] != 'w' && failOpenRead)) {
      return f;
    }

    if (mode[0] == 'w') {
      files[p].clear();
    } else if (!exists(p)) {
      return f;
    }

    f.fs = this;
    f.path = p;
    f.opened = true;
    return f;
  }
} LittleFS;

inline size_t File::size() const {
  return fs->files[path].size();
}

inline size_t File::read(uint8_t* d, size_t n) {
  if (n > size()) {
    n = size();
  }

  if (fs->shortRead && n > 0) {
    --n;
  }

  memcpy(d, fs->files[path].data(), n);
  return n;
}

inline size_t File::write(const uint8_t* p, size_t n) {
  ++fs->writes;

  if (fs->failWrite) {
    n /= 2;
  }

  fs->files[path].insert(fs->files[path].end(), p, p + n);
  return n;
}
