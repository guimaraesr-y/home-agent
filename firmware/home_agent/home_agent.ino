#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <WiFiManager.h>
#include <EEPROM.h>
#include <lwip/etharp.h>
#include <flash_hal.h>

#include "mode_record.h"
#include "wol.h"
#include "wake_policy.h"
#include "icmp_probe.h"
#include "settings_store.h"
#include "ota.h"

#if __has_include("config.local.h")
#include "config.local.h"
#else
#define HOME_WIFI_SSID ""
#define HOME_WIFI_PASSWORD ""
#define HOME_SETUP_PASSWORD ""
#define HOME_API_TOKEN ""
#define HOME_TARGET_MAC ""
#define HOME_TARGET_IP ""
#define HOME_TARGET_PORT 445
#define HOME_AUTO_DEFAULT false
#endif
#ifndef HOME_TARGET_ALT_PORT
#define HOME_TARGET_ALT_PORT 0
#endif

using home_agent::decodeMode;
using home_agent::IcmpProbe;
using home_agent::kPacketSize;
using home_agent::magicPacket;
using home_agent::Observation;
using home_agent::Ota;
using home_agent::parseMac;
using home_agent::sameConfig;
using home_agent::Settings;
using home_agent::SettingsStore;
using home_agent::StoredMode;
using home_agent::validTarget;
using home_agent::WakePolicy;

ESP8266WebServer server(80);
WiFiUDP udp;
WiFiManager wm;
WakePolicy policy;
SettingsStore store;
Settings settings;
Ota ota;
IcmpProbe icmp;
bool configured = false, serving = false, hasSent = false, monitorValid = false, portal = false;
bool configWritten = false, storageFault = false;
uint32_t lastSent = 0, lastProbe = 0, lastReconnect = 0, reconnectDelay = 5000, lastWrite = 0,
         portalStart = 0;
bool buttonDown = false, buttonLatched = false;
uint32_t buttonStart = 0;
const char* observation = "unknown";
const char* lastResult = "none";

uint32_t pack(IPAddress ip) {
  return static_cast<uint32_t>(ip[0]) << 24 | static_cast<uint32_t>(ip[1]) << 16 |
         static_cast<uint32_t>(ip[2]) << 8 | ip[3];
}

IPAddress unpack(uint32_t ip) {
  return IPAddress(ip >> 24, ip >> 16, ip >> 8, ip);
}

bool authorized() {
  String expected = String("Bearer ") + HOME_API_TOKEN, actual = server.header("Authorization");
  if (expected.length() != actual.length()) {
    return false;
  }
  unsigned diff = 0;
  for (size_t i = 0; i < expected.length(); ++i) {
    diff |= expected[i] ^ actual[i];
  }
  return diff == 0;
}

void error(int status, const char* msg) {
  server.send(status, "application/json", String("{\"error\":\"") + msg + "\"}");
}

bool requireAuth() {
  if (authorized()) {
    return true;
  }
  error(401, "unauthorized");
  return false;
}

bool localTarget(const Settings& s) {
  uint32_t own = pack(WiFi.localIP()), mask = pack(WiFi.subnetMask());
  return validTarget(s) && mask && ((own & mask) == (s.ip & mask)) && s.ip != own &&
         s.ip != (own & mask) && s.ip != ((own & mask) | ~mask) && s.ip != pack(WiFi.gatewayIP());
}

bool sendMagic() {
  if (WiFi.status() != WL_CONNECTED || !validTarget(settings)) {
    return false;
  }

  uint8_t packet[kPacketSize];
  magicPacket(settings.mac, packet);
  IPAddress ip = WiFi.localIP(), mask = WiFi.subnetMask(), broadcast;
  for (int i = 0; i < 4; ++i) {
    broadcast[i] = ip[i] | static_cast<uint8_t>(~mask[i]);
  }

  if (!udp.beginPacket(broadcast, 9)) {
    return false;
  }
  size_t n = udp.write(packet, sizeof(packet));
  int result = udp.endPacket();
  if (n != sizeof(packet) || !result) {
    return false;
  }

  hasSent = true;
  lastSent = millis();
  return true;
}

// ARP is used only as an identity check, never as proof of current reachability.
int macIdentity(IPAddress ip) {
  ip4_addr_t addr;
  IP4_ADDR(&addr, ip[0], ip[1], ip[2], ip[3]);
  auto own = WiFi.localIP();
  ip4_addr_t ownAddr;
  IP4_ADDR(&ownAddr, own[0], own[1], own[2], own[3]);
  for (netif* n = netif_list; n; n = n->next) {
    if (!ip4_addr_cmp(netif_ip4_addr(n), &ownAddr)) {
      continue;
    }
    struct eth_addr* eth = nullptr;
    const ip4_addr_t* found = nullptr;
    if (etharp_find_addr(n, &addr, &eth, &found) >= 0 && eth) {
      return memcmp(eth->addr, settings.mac, 6) == 0 ? 1 : -1;
    }
  }
  return 0;
}

bool tcpProbe(IPAddress ip, uint16_t port) {
  if (!port) {
    return false;
  }
  WiFiClient c;
  c.setTimeout(350);
  bool ok = c.connect(ip, port);
  c.stop();
  return ok;
}

Observation probe() {
  if (!localTarget(settings)) {
    observation = "invalid_target";
    return Observation::Unknown;
  }
  IPAddress ip = unpack(settings.ip);
  bool online = icmp.ping(ip) || tcpProbe(ip, settings.port);
  if (!online && settings.alternate != settings.port) {
    online = tcpProbe(ip, settings.alternate);
  }

  if (WiFi.status() != WL_CONNECTED) {
    observation = "unknown";
    return Observation::Unknown;
  }

  int identity = macIdentity(ip);
  if (identity < 0) {
    observation = "identity_mismatch";
    return Observation::Unknown;
  }
  if (online) {
    observation = identity > 0 ? "reachable" : "identity_unknown";
    return identity > 0 ? Observation::Reachable : Observation::Unknown;
  }
  observation = "unreachable";
  return Observation::Unreachable;
}

void health() {
  if (!requireAuth()) {
    return;
  }

  char mac[18];
  snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", settings.mac[0], settings.mac[1],
           settings.mac[2], settings.mac[3], settings.mac[4], settings.mac[5]);

  String body =
      String(
          "{\"agent\":\"home-agent\",\"version\":\"0.3.0\",\"online\":true,\"pc_observation\":\"") +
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

bool apply(Settings next, bool emergency = false) {
  if (!validTarget(next)) {
    error(400, "invalid_target");
    return false;
  }
  if (!emergency && configWritten && static_cast<uint32_t>(millis() - lastWrite) < 5000 &&
      !sameConfig(settings, next)) {
    error(429, "configuration_rate_limited");
    return false;
  }
  if (!store.save(next)) {
    storageFault = true;
    policy.setAuto(false);
    error(503, "persistence_failed");
    return false;
  }
  if (!sameConfig(settings, next)) {
    configWritten = true;
    lastWrite = millis();
  }

  settings = next;
  storageFault = false;
  monitorValid = true;
  return true;
}

void wake() {
  if (!requireAuth()) {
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

void mode() {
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

bool parsePort(String s, uint16_t& out, bool optional) {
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

void configure() {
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

void startStation() {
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

void openPortal() {
  if (serving) {
    server.stop();
    udp.stop();
    if (store.ready()) {
      ota.cancel();
    }
    serving = false;
  }
  observation = "unknown";
  policy.observe(Observation::Unknown);
  String name = String("HomeAgent-Setup-") + String(ESP.getChipId(), HEX);
  Serial.println(String("Provisioning network: ") + name);
  portalStart = millis();
  wm.startConfigPortal(name.c_str(), HOME_SETUP_PASSWORD);
  portal = wm.getConfigPortalActive();
}

void checkSetupButton(uint32_t now) {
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

void setup() {
  Serial.begin(115200);
  delay(100);
  uint8_t p[kPacketSize], m[6] = {2, 1, 2, 3, 4, 5};
  magicPacket(m, p);
  bool ok = true;
  for (size_t i = 0; i < 6; ++i) {
    ok &= p[i] == 255;
  }
  for (size_t i = 6; i < sizeof(p); ++i) {
    ok &= p[i] == m[(i - 6) % 6];
  }

  Serial.println(ok ? "SELFTEST WOL PASS" : "SELFTEST WOL FAIL");

  configured = ok && strlen(HOME_API_TOKEN) >= 32 &&
               strcmp(HOME_API_TOKEN, "REPLACE_WITH_RANDOM_32_CHAR_TOKEN") &&
               strlen(HOME_SETUP_PASSWORD) >= 8 && strlen(HOME_SETUP_PASSWORD) <= 63 &&
               strcmp(HOME_SETUP_PASSWORD, "REPLACE_WITH_UNIQUE_SETUP_PASSWORD");
  if (!configured) {
    Serial.println("Invalid API/setup credentials; disabled.");
    return;
  }

  pinMode(0, INPUT_PULLUP);
  bool mounted = store.begin();
  if (!mounted || !store.load(settings)) {
    IPAddress ip;
    if (ip.fromString(HOME_TARGET_IP)) {
      settings.ip = pack(ip);
    }
    parseMac(HOME_TARGET_MAC, settings.mac);
    settings.port = HOME_TARGET_PORT;
    settings.alternate = HOME_TARGET_ALT_PORT;
    EEPROM.begin(sizeof(uint32_t));
    uint32_t raw = 0;
    EEPROM.get(0, raw);
    // Never resurrect a legacy auto setting if new records exist but are corrupted.
    settings.automatic = (!store.hasRecords() && (decodeMode(raw) == StoredMode::Auto ||
                                                  (raw == 0xffffffffu && HOME_AUTO_DEFAULT)))
                             ? 1
                             : 0;
    if (mounted && validTarget(settings) && !store.save(settings)) {
      storageFault = true;
    }
  }

  monitorValid = validTarget(settings);
  policy.setAuto(mounted && !storageFault && store.persisted() && monitorValid &&
                 settings.automatic);
  if (mounted) {
    LittleFS.remove("/ota.pending");
    ota.begin();
  }

  wm.setDebugOutput(false);
  wm.setConfigPortalBlocking(false);
  wm.setConfigPortalTimeout(300);
  wm.setConnectTimeout(15);
  if (!strlen(HOME_WIFI_SSID) && !wm.getWiFiIsSaved()) {
    openPortal();
  } else {
    startStation();
  }

  server.collectHeaders("Authorization");
  server.on("/health", HTTP_GET, health);
  server.on("/diagnostics", HTTP_GET, health);
  server.on("/wake", HTTP_POST, wake);
  server.on("/mode", HTTP_POST, mode);
  server.on("/config", HTTP_POST, configure);
  server.on(
      "/ota", HTTP_POST,
      [] {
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
      [] { ota.upload(server.upload(), authorized(), store.ready()); });
  server.onNotFound([]() { error(404, "not_found"); });
}

void loop() {
  if (!configured) {
    delay(100);
    return;
  }
  uint32_t now = millis();
  checkSetupButton(now);

  if (portal) {
    wm.process();
    if (wm.getConfigPortalActive() && static_cast<uint32_t>(now - portalStart) >= 300000) {
      wm.stopConfigPortal();
    }
    portal = wm.getConfigPortalActive();
    if (portal) {
      delay(5);
      return;
    }
    startStation();
  }

  if (WiFi.status() != WL_CONNECTED) {
    if (serving) {
      server.stop();
      udp.stop();
      if (store.ready()) {
        ota.cancel();
      }
      serving = false;
    }
    observation = "unknown";
    policy.observe(Observation::Unknown);
    if (static_cast<uint32_t>(now - lastReconnect) >= reconnectDelay) {
      startStation();
      reconnectDelay = reconnectDelay >= 30000 ? 60000 : reconnectDelay * 2;
    }
    delay(20);
    return;
  }

  if (!serving) {
    server.begin();
    serving = true;
    lastProbe = millis();
    reconnectDelay = 5000;
    Serial.print("Home Agent IP: ");
    Serial.println(WiFi.localIP());
  }

  server.handleClient();
  now = millis();
  if (monitorValid && static_cast<uint32_t>(now - lastProbe) >= 15000) {
    lastProbe = now;
    policy.observe(probe());
    now = millis();
    if (policy.due(now) && (!hasSent || static_cast<uint32_t>(now - lastSent) >= 3000)) {
      bool sent = sendMagic();
      policy.attempted(millis(), sent);
      lastResult = sent ? "auto_packet_sent" : "send_failed";
      Serial.println(lastResult);
    }
  }
  delay(5);
}
