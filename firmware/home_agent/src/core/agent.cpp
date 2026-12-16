#include "agent.h"
#include <inttypes.h>

#include "../config/agent_config.h"
#include "../wake/wol.h"
#include "../cloud/boot_reason.h"

namespace home_agent {

bool Agent::selfTest() {
  uint8_t p[kPacketSize];
  uint8_t m[6] = {2, 1, 2, 3, 4, 5};
  magicPacket(m, p);
  bool ok = true;

  for (size_t i = 0; i < 6; ++i) {
    ok &= p[i] == 255;
  }

  for (size_t i = 6; i < sizeof(p); ++i) {
    ok &= p[i] == m[(i - 6) % 6];
  }

  Serial.println(ok ? "SELFTEST WOL PASS" : "SELFTEST WOL FAIL");
  return ok;
}

void Agent::setup() {
  Serial.begin(115200);
  delay(100);

  const bool ok = selfTest();
  configured = ok && strlen(HOME_API_TOKEN) >= 32 &&
               strcmp(HOME_API_TOKEN, "REPLACE_WITH_RANDOM_32_CHAR_TOKEN") &&
               strlen(HOME_SETUP_PASSWORD) >= 8 && strlen(HOME_SETUP_PASSWORD) <= 63 &&
               strcmp(HOME_SETUP_PASSWORD, "REPLACE_WITH_UNIQUE_SETUP_PASSWORD");
  if (!configured) {
    Serial.println("Invalid API/setup credentials; disabled.");
    return;
  }

  const auto* resetInfo = ESP.getResetInfoPtr();
  bootReason = resetReasonName(resetInfo ? resetInfo->reason : UINT32_MAX);
  const uint32_t nonceA = ESP.random();
  const uint32_t nonceB = ESP.random();
  snprintf(bootId, sizeof(bootId), "%08" PRIx32 "%08" PRIx32, nonceA, nonceB);
  pinMode(0, INPUT_PULLUP);
  loadSettings();

  wm.setDebugOutput(false);
  wm.setConfigPortalBlocking(false);
  wm.setConfigPortalTimeout(300);
  wm.setConnectTimeout(15);

  if (!strlen(HOME_WIFI_SSID) && !wm.getWiFiIsSaved()) {
    openPortal();
  } else {
    startStation();
  }

  registerRoutes();
}

void Agent::loop() {
  if (!configured) {
    delay(100);
    return;
  }

  checkSetupButton(millis());

  if (!serviceNetwork()) {
    return;
  }

  server.handleClient();
  monitor(millis());
  monitorHome(millis());
  serviceCloud(millis());
  discoverNetwork(millis());
  delay(5);
}

}  // namespace home_agent
