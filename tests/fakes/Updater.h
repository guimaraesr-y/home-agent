#pragma once
#include <LittleFS.h>

constexpr int U_FLASH = 0;

struct FakeUpdater {
  bool signature = false, beginOk = true, endOk = true, shortWrite = false, running = false;
  unsigned begins = 0, ends = 0;
  size_t expected = 0;

  template <typename H, typename V>
  void installSignature(H*, V*) {
    signature = true;
  }

  bool begin(size_t n, int) {
    ++begins;
    expected = n;
    running = beginOk;
    return running;
  }

  size_t writeStream(File& f) {
    return f.size() - (shortWrite ? 1 : 0);
  }

  bool end(bool) {
    ++ends;
    running = false;
    return endOk && !shortWrite;
  }

  bool isRunning() const {
    return running;
  }
} Update;
