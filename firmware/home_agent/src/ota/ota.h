#pragma once

#include <ESP8266WebServer.h>
#include <LittleFS.h>
#include <Updater.h>
#include <BearSSLHelpers.h>

#if !defined(HOME_AGENT_HOST_TEST) && __has_include("../../ota_public.local.h")
#include "../../ota_public.local.h"
#endif

namespace home_agent {

class Ota {
 public:
  void begin() {
#ifdef HOME_OTA_PUBLIC_KEY
    static BearSSL::PublicKey key(HOME_OTA_PUBLIC_KEY);
    static BearSSL::HashSHA256 hash;
    static BearSSL::SigningVerifier verify(&key);

    if (key.isRSA()) {
      Update.installSignature(&hash, &verify);
      enabled_ = true;
    }
#endif
  }

  bool enabled() const {
    return enabled_;
  }

  bool busy() const {
    return active_;
  }

  void upload(HTTPUpload& u, bool auth, bool storage) {
    if (u.status == UPLOAD_FILE_START) {
      if (started_) {
        discard();
        failed_ = true;
        return;
      }

      started_ = true;
      failed_ = false;
      total_ = 0;

      if (!auth || !enabled_ || !storage || u.name != "firmware") {
        failed_ = true;
        return;
      }

      LittleFS.remove(path);
      file_ = LittleFS.open(path, "w");
      active_ = static_cast<bool>(file_);
      failed_ = !active_;
    } else if (u.status == UPLOAD_FILE_WRITE && active_ && !failed_) {
      if (!auth || u.currentSize > maxBytes - total_ ||
          file_.write(u.buf, u.currentSize) != u.currentSize) {
        discard();
        failed_ = true;
      } else {
        total_ += u.currentSize;
      }
    } else if (u.status == UPLOAD_FILE_END && active_) {
      file_.flush();
      file_.close();
      active_ = false;
      complete_ = !failed_ && total_ >= 512 && total_ % 4 == 0 && total_ == u.totalSize;
    } else if (u.status == UPLOAD_FILE_ABORTED) {
      if (storage) {
        cancel();
      }

      failed_ = true;
    }
  }

  bool finish(bool auth) {
    bool ok = false;

    if (auth && enabled_ && complete_ && !failed_) {
      File f = LittleFS.open(path, "r");

      if (f && f.size() == total_ && total_ <= maxBytes && Update.begin(total_, U_FLASH)) {
        size_t written = Update.writeStream(f);

        if (written == total_) {
          ok = Update.end(false);
        } else if (Update.isRunning()) {
          Update.end(false);
        }
      }

      f.close();
    }

    cancel();
    return ok;
  }

  void cancel() {
    discard();
    started_ = false;
    failed_ = false;
  }

 private:
  void discard() {
    if (file_) {
      file_.close();
    }

    active_ = complete_ = false;
    total_ = 0;

    if (LittleFS.exists(path)) {
      LittleFS.remove(path);
    }
  }

  static constexpr size_t maxBytes = 900000;
  const char* path = "/ota.pending";
  File file_;
  size_t total_ = 0;
  bool enabled_ = false;

  // Per-request staging state.
  bool active_ = false;
  bool complete_ = false;
  bool failed_ = false;
  bool started_ = false;
};
}  // namespace home_agent
