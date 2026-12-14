#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

enum UploadStatus {
  UPLOAD_FILE_START,
  UPLOAD_FILE_WRITE,
  UPLOAD_FILE_END,
  UPLOAD_FILE_ABORTED
};

struct HTTPUpload {
  UploadStatus status = UPLOAD_FILE_START;
  std::string name = "firmware";
  size_t currentSize = 0;
  size_t totalSize = 0;
  uint8_t buf[1024] = {};
};

class ESP8266WebServer {
 public:
  explicit ESP8266WebServer(int) {}

  unsigned starts = 0;
  unsigned stops = 0;

  void begin() {
    ++starts;
  }

  void stop() {
    ++stops;
  }
};
