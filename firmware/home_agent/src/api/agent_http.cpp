#include "../core/agent.h"

#include "../config/agent_config.h"
#include "../wake/wol.h"

namespace home_agent {

bool Agent::authorized() {
  const String expected = String("Bearer ") + HOME_API_TOKEN;
  const String actual = server.header("Authorization");

  if (expected.length() != actual.length()) {
    return false;
  }

  unsigned diff = 0;

  for (size_t i = 0; i < expected.length(); ++i) {
    diff |= expected[i] ^ actual[i];
  }

  return diff == 0;
}

void Agent::error(int status, const char* msg) {
  server.send(status, "application/json", String("{\"error\":\"") + msg + "\"}");
}

bool Agent::requireAuth() {
  if (authorized()) {
    return true;
  }

  error(401, "unauthorized");
  return false;
}

void Agent::health() {
  if (!requireAuth()) {
    return;
  }

  char mac[18];
  snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", settings.mac[0], settings.mac[1],
           settings.mac[2], settings.mac[3], settings.mac[4], settings.mac[5]);

  String body =
      String(
          "{\"agent\":\"home-agent\",\"version\":\"0.4.0\",\"online\":true,\"pc_observation\":\"") +
      observation + "\",\"mode\":\"" + (policy.enabled() ? "auto" : "manual") + "\",\"state\":\"" +
      policy.state(millis()) + "\",\"attempts\":" + String(policy.attempts()) +
      ",\"send_failures\":" + String(policy.failures()) +
      ",\"retry_ms\":" + String(policy.remaining(millis())) + ",\"last_result\":\"" + lastResult +
      "\",\"mode_persisted\":" + (store.persisted() && !storageFault ? "true" : "false") +
      ",\"storage_ready\":" + (store.ready() ? "true" : "false") +
      ",\"ota_enabled\":" + (ota.enabled() && store.ready() ? "true" : "false") +
      ",\"target_ip\":\"" + unpack(settings.ip).toString() + "\",\"target_mac\":\"" + mac +
      "\",\"port\":" + String(settings.port) + ",\"alternate_port\":" + String(settings.alternate) +
      ",\"rssi\":" + String(WiFi.RSSI()) + ",\"free_heap\":" + String(ESP.getFreeHeap()) +
      ",\"uptime_ms\":" + String(millis()) + "}";

  server.send(200, "application/json", body);
}

void Agent::wake() {
  if (!requireAuth()) {
    return;
  }

  if (!localTarget(settings)) {
    error(409, "invalid_monitor");
    return;
  }

  if (hasSent && static_cast<uint32_t>(millis() - lastSent) < 3000) {
    error(429, "rate_limited");
    return;
  }

  if (!sendMagic()) {
    lastResult = "send_failed";
    error(503, "udp_send_failed");
    return;
  }

  lastResult = "manual_packet_sent";
  server.send(202, "application/json", "{\"status\":\"packet_sent\",\"boot_confirmed\":false}");
}

void Agent::mode() {
  if (!requireAuth()) {
    return;
  }

  String value = server.arg("mode");

  if (value != "manual" && value != "auto") {
    error(400, "invalid_mode");
    return;
  }

  bool automatic = value == "auto";

  if (automatic && !localTarget(settings)) {
    error(409, "invalid_monitor");
    return;
  }

  Settings next = settings;
  next.automatic = automatic;

  if (!automatic) {
    policy.setAuto(false);
  }

  if (!apply(next, !automatic)) {
    return;
  }

  policy.setAuto(automatic);
  health();
}

bool Agent::parsePort(String s, uint16_t& out, bool optional) {
  if (!s.length() || s.length() > 5) {
    return false;
  }

  uint32_t v = 0;

  for (size_t i = 0; i < s.length(); ++i) {
    if (s[i] < '0' || s[i] > '9') {
      return false;
    }

    v = v * 10 + s[i] - '0';
  }

  if (v > 65535 || (!optional && !v)) {
    return false;
  }

  out = v;
  return true;
}

void Agent::configure() {
  if (!requireAuth()) {
    return;
  }

  if (policy.enabled()) {
    error(409, "switch_to_manual_first");
    return;
  }

  Settings next = settings;
  next.automatic = 0;
  IPAddress ip;

  if (!ip.fromString(server.arg("ip")) || !parseMac(server.arg("mac").c_str(), next.mac) ||
      !parsePort(server.arg("port"), next.port, false) ||
      !parsePort(server.arg("alternate_port"), next.alternate, true)) {
    error(400, "invalid_configuration");
    return;
  }

  next.ip = pack(ip);

  if (!localTarget(next)) {
    error(400, "target_not_on_local_subnet");
    return;
  }

  if (!apply(next)) {
    return;
  }

  policy.reset();
  observation = "unknown";
  health();
}

void Agent::registerRoutes() {
  server.collectHeaders("Authorization");
  server.on("/health", HTTP_GET, [this] {
    health();
  });
  server.on("/diagnostics", HTTP_GET, [this] {
    health();
  });
  server.on("/monitoring", HTTP_GET, [this] {
    if (requireAuth()) {
      server.send(200, "application/json", monitoringJson());
    }
  });
  server.on("/wake", HTTP_POST, [this] {
    wake();
  });
  server.on("/mode", HTTP_POST, [this] {
    mode();
  });
  server.on("/config", HTTP_POST, [this] {
    configure();
  });
  server.on(
      "/ota", HTTP_POST,
      [this] {
        if (!requireAuth()) {
          if (store.ready()) {
            ota.cancel();
          }

          return;
        }

        if (!ota.enabled() || !store.ready()) {
          error(503, "ota_disabled");
          return;
        }

        if (!ota.finish(true)) {
          error(400, "invalid_or_unsigned_firmware");
          return;
        }

        server.send(200, "application/json", "{\"status\":\"verified_rebooting\"}");
        delay(150);
        ESP.restart();
      },
      [this] {
        ota.upload(server.upload(), authorized(), store.ready());
      });
  server.onNotFound([this]() {
    error(404, "not_found");
  });
}

}  // namespace home_agent
