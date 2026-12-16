#include "../core/agent.h"

#include "../config/agent_config.h"

namespace home_agent {

void Agent::startStation() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);

  if (strlen(HOME_WIFI_SSID)) {
    WiFi.persistent(false);
    WiFi.begin(HOME_WIFI_SSID, HOME_WIFI_PASSWORD);
  } else {
    WiFi.begin();
  }

  lastReconnect = millis();
}

void Agent::stopServices() {
  server.stop();
  udp.stop();

  if (store.ready()) {
    ota.cancel();
  }

  serving = false;
  inventory.reset();

  if (strcmp(cloudStatus, "disabled")) {
    cloudStatus = "disconnected";
  }
}

void Agent::openPortal() {
  if (serving) {
    stopServices();
  }

  observation = "unknown";
  policy.observe(Observation::Unknown);
  String name = String("HomeAgent-Setup-") + String(ESP.getChipId(), HEX);
  Serial.println(String("Provisioning network: ") + name);
  portalStart = millis();
  wm.startConfigPortal(name.c_str(), HOME_SETUP_PASSWORD);
  portal = wm.getConfigPortalActive();
}

void Agent::checkSetupButton(uint32_t now) {
  if (strlen(HOME_WIFI_SSID)) {
    return;
  }

  if (digitalRead(0) == LOW) {
    if (!buttonDown) {
      buttonDown = true;
      buttonStart = now;
    }

    if (!buttonLatched && static_cast<uint32_t>(now - buttonStart) >= 3000) {
      buttonLatched = true;

      if (!portal) {
        openPortal();
      }
    }
  } else {
    buttonDown = false;
    buttonLatched = false;
  }
}

bool Agent::serviceNetwork() {
  if (portal) {
    wm.process();
    // Portal operations may advance millis(); never subtract a stale loop timestamp.

    if (wm.getConfigPortalActive() && static_cast<uint32_t>(millis() - portalStart) >= 300000) {
      wm.stopConfigPortal();
    }

    portal = wm.getConfigPortalActive();

    if (portal) {
      delay(5);
      return false;
    }

    startStation();
  }

  if (WiFi.status() != WL_CONNECTED) {
    if (serving) {
      stopServices();
    }

    observation = "unknown";
    policy.observe(Observation::Unknown);

    if (static_cast<uint32_t>(millis() - lastReconnect) >= reconnectDelay) {
      startStation();
      reconnectDelay = reconnectDelay >= 30000 ? 60000 : reconnectDelay * 2;
    }

    delay(20);
    return false;
  }

  if (!serving) {
    server.begin();
    serving = true;
    lastProbe = millis();
    homeMonitor.reset(lastProbe);
    reconnectDelay = 5000;
    Serial.print("Home Agent IP: ");
    Serial.println(WiFi.localIP());
  }

  return true;
}

}  // namespace home_agent
