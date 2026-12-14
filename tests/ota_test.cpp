#define HOME_AGENT_HOST_TEST 1
#define HOME_OTA_PUBLIC_KEY "test-only-fake-key"
#include "../firmware/home_agent/src/ota/ota.h"
#include <cassert>

using home_agent::Ota;

void start(Ota& ota, HTTPUpload& u, bool auth = true, bool storage = true) {
  u.status = UPLOAD_FILE_START;
  ota.upload(u, auth, storage);
}

void write(Ota& ota, HTTPUpload& u, size_t n, bool auth = true) {
  u.status = UPLOAD_FILE_WRITE;
  u.currentSize = n;
  ota.upload(u, auth, true);
}

void finishUpload(Ota& ota, HTTPUpload& u, size_t n) {
  u.status = UPLOAD_FILE_END;
  u.totalSize = n;
  ota.upload(u, true, true);
}

void stage(Ota& ota, HTTPUpload& u) {
  start(ota, u);
  assert(ota.busy());
  write(ota, u, 256);
  write(ota, u, 256);
  finishUpload(ota, u, 512);
  assert(!ota.busy());
}

int main() {
  Ota ota;
  HTTPUpload u;
  assert(!ota.enabled());
  start(ota, u);
  assert(!ota.finish(true));
  ota.begin();
  assert(ota.enabled() && Update.signature);

  start(ota, u, false);
  assert(!ota.finish(true) && Update.begins == 0);
  start(ota, u, true, false);
  assert(!ota.finish(true) && Update.begins == 0);
  u.name = "wrong";
  start(ota, u);
  assert(!ota.finish(true));
  u.name = "firmware";

  start(ota, u);
  start(ota, u);
  assert(!ota.finish(true));
  start(ota, u);
  write(ota, u, 512, false);
  assert(!ota.finish(true));
  start(ota, u);
  write(ota, u, 900001);
  assert(!ota.finish(true));
  start(ota, u);
  LittleFS.failWrite = true;
  write(ota, u, 512);
  LittleFS.failWrite = false;
  assert(!ota.finish(true));
  start(ota, u);
  write(ota, u, 508);
  finishUpload(ota, u, 508);
  assert(!ota.finish(true));
  start(ota, u);
  write(ota, u, 512);
  finishUpload(ota, u, 516);
  assert(!ota.finish(true));
  start(ota, u);
  write(ota, u, 512);
  u.status = UPLOAD_FILE_ABORTED;
  ota.upload(u, true, true);
  assert(!ota.finish(true));
  assert(!LittleFS.exists("/ota.pending"));

  stage(ota, u);
  assert(!ota.finish(false));
  stage(ota, u);
  Update.beginOk = false;
  assert(!ota.finish(true));
  Update.beginOk = true;
  stage(ota, u);
  Update.shortWrite = true;
  assert(!ota.finish(true) && !Update.running);
  Update.shortWrite = false;
  stage(ota, u);
  Update.endOk = false;
  assert(!ota.finish(true));
  Update.endOk = true;
  stage(ota, u);
  assert(ota.finish(true));
  assert(!LittleFS.exists("/ota.pending") && !Update.running);
  assert(!ota.finish(true));
}
