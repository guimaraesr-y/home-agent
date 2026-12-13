#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include "wol.h"
#if __has_include("config.local.h")
#include "config.local.h"
#else
#define HOME_WIFI_SSID ""
#define HOME_WIFI_PASSWORD ""
#define HOME_API_TOKEN ""
#define HOME_TARGET_MAC ""
#endif

ESP8266WebServer server(80);
WiFiUDP udp;
uint8_t targetMac[6];
bool configured = false;
bool hasSent = false;
uint32_t lastSent = 0;
bool serving = false;

bool authorized() {
  String expected = String("Bearer ") + HOME_API_TOKEN;
  String supplied = server.header("Authorization");
  if (expected.length() != supplied.length()) return false;
  unsigned diff = 0;
  for (size_t i = 0; i < expected.length(); ++i) diff |= expected[i] ^ supplied[i];
  return diff == 0;
}
bool requireAuth() {
  if (authorized()) return true;
  server.send(401, "application/json", "{\"error\":\"unauthorized\"}");
  return false;
}
void health() {
  if (!requireAuth()) return;
  server.send(200, "application/json", "{\"agent\":\"home-agent\",\"version\":\"0.1.0\",\"online\":true}");
}
void wake() {
  if (!requireAuth()) return;
  uint32_t now = millis();
  if (hasSent && now - lastSent < 3000) {
    server.send(429, "application/json", "{\"error\":\"rate_limited\"}");
    return;
  }
  uint8_t packet[home_agent::packet_size];
  home_agent::magicPacket(targetMac, packet);
  IPAddress ip = WiFi.localIP(), mask = WiFi.subnetMask(), broadcast;
  for (int i = 0; i < 4; ++i) broadcast[i] = ip[i] | static_cast<uint8_t>(~mask[i]);
  if (!udp.beginPacket(broadcast, 9)) {
    server.send(503, "application/json", "{\"error\":\"udp_start_failed\"}");
    return;
  }
  size_t written = udp.write(packet, sizeof(packet));
  int result = udp.endPacket();
  if (written != sizeof(packet) || !result) {
    server.send(503, "application/json", "{\"error\":\"udp_send_failed\"}");
    return;
  }
  hasSent = true;
  lastSent = now;
  server.send(202, "application/json", "{\"status\":\"packet_sent\",\"boot_confirmed\":false}");
}
void setup() {
  Serial.begin(115200);
  configured = strlen(HOME_WIFI_SSID) > 0 && strlen(HOME_API_TOKEN) >= 32 &&
    strcmp(HOME_API_TOKEN, "REPLACE_WITH_RANDOM_32_CHAR_TOKEN") != 0 &&
    home_agent::parseMac(HOME_TARGET_MAC, targetMac);
  if (!configured) { Serial.println("Configuration missing or invalid; service disabled."); return; }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(HOME_WIFI_SSID, HOME_WIFI_PASSWORD);
  const char* headers[] = {"Authorization"};
  server.collectHeaders(headers, 1);
  server.on("/health", HTTP_GET, health);
  server.on("/wake", HTTP_POST, wake);
  server.onNotFound([](){server.send(404, "application/json", "{\"error\":\"not_found\"}");});
}
void loop() {
  if (!configured) { delay(100); return; }
  if (WiFi.status() == WL_CONNECTED) {
    if (!serving) {
      server.begin();
      serving = true;
      Serial.print("Home Agent IP: "); Serial.println(WiFi.localIP());
    }
    server.handleClient();
  } else if (serving) {
    server.stop();
    udp.stop();
    serving = false;
  }
  delay(5);
}
