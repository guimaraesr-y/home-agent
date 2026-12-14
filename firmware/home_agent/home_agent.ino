#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <WiFiManager.h>
#include <EEPROM.h>
#include "mode_record.h"
#include "wol.h"
#include "wake_policy.h"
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
ESP8266WebServer server(80);
WiFiUDP udp;
WiFiManager wm;
home_agent::WakePolicy policy;
uint8_t targetMac[6];
IPAddress targetIP;
bool configured = false, serving = false, hasSent = false, monitorValid = false;
uint32_t lastSent = 0, lastProbe = 0;
const char* observation = "unknown";
bool modePersisted = false;
bool loadMode() {
  EEPROM.begin(sizeof(uint32_t));
  uint32_t raw=0;
  EEPROM.get(0,raw);
  auto mode=home_agent::decodeMode(raw);
  modePersisted=mode!=home_agent::StoredMode::Invalid;
  // Blank flash can use an explicit build default; corrupt records fail closed.
  return mode==home_agent::StoredMode::Auto ||
    (raw==0xffffffffu && HOME_AUTO_DEFAULT);
}
bool saveMode(bool automatic) {
  uint32_t raw=0, desired=home_agent::encodeMode(automatic);
  EEPROM.get(0,raw);
  // Do not write flash on repeated identical requests.
  if(raw!=desired || !modePersisted) {
    EEPROM.put(0,desired);
    if(!EEPROM.commit()) {
      modePersisted=false;
      // Discard dirty RAM buffer and reload the flash contents.
      EEPROM.begin(sizeof(uint32_t));
      return false;
    }
  }
  modePersisted=true;
  return true;
}
bool authorized() {
  String expected = String("Bearer ") + HOME_API_TOKEN;
  String supplied = server.header("Authorization");
  if (expected.length() != supplied.length()) return false;
  unsigned diff = 0;
  for (size_t i=0;i<expected.length();++i) diff |= expected[i] ^ supplied[i];
  return diff == 0;
}
bool requireAuth() {
  if (authorized()) return true;
  server.send(401,"application/json","{\"error\":\"unauthorized\"}");
  return false;
}
bool sendMagic() {
  if (WiFi.status()!=WL_CONNECTED) return false;
  uint8_t packet[home_agent::packet_size];
  home_agent::magicPacket(targetMac,packet);
  IPAddress ip=WiFi.localIP(), mask=WiFi.subnetMask(), broadcast;
  for (int i=0;i<4;++i) broadcast[i]=ip[i] | static_cast<uint8_t>(~mask[i]);
  if (!udp.beginPacket(broadcast,9)) return false;
  size_t written=udp.write(packet,sizeof(packet));
  int result=udp.endPacket();
  if (written!=sizeof(packet) || !result) return false;
  hasSent=true; lastSent=millis(); return true;
}
void health() {
  if (!requireAuth()) return;
  String body=String("{\"agent\":\"home-agent\",\"version\":\"0.2.1\",\"online\":true,\"pc_observation\":\"")+observation+"\",\"mode\":\""+(policy.enabled()?"auto":"manual")+"\",\"attempts\":"+String(policy.attempts())+",\"mode_persisted\":"+(modePersisted?"true":"false")+"}";
  server.send(200,"application/json",body);
}
void wake() {
  if (!requireAuth()) return;
  if (hasSent && uint32_t(millis()-lastSent)<3000) {
    server.send(429,"application/json","{\"error\":\"rate_limited\"}"); return;
  }
  if (!sendMagic()) {server.send(503,"application/json","{\"error\":\"udp_send_failed\"}");return;}
  server.send(202,"application/json","{\"status\":\"packet_sent\",\"boot_confirmed\":false}");
}
void mode() {
  if (!requireAuth()) return;
  String value=server.arg("mode");
  if (value!="manual" && value!="auto") {server.send(400,"application/json","{\"error\":\"invalid_mode\"}");return;}
  if (value=="auto" && !monitorValid) {server.send(409,"application/json","{\"error\":\"monitor_not_configured\"}");return;}
  bool automatic=value=="auto";
  // Persist first; do not report success or enable auto if flash write failed.
  if(!saveMode(automatic)) {
    policy.setAuto(false);
    server.send(503,"application/json","{\"error\":\"mode_persistence_failed\"}");
    return;
  }
  policy.setAuto(automatic);
  health();
}
void setup() {
  Serial.begin(115200);
  delay(100);
  uint8_t p[home_agent::packet_size];
  uint8_t testMac[6]={2,1,2,3,4,5};
  home_agent::magicPacket(testMac,p);
  bool ok=true;
  for(size_t i=0;i<6;++i) ok=ok && p[i]==255;
  for(size_t i=6;i<sizeof(p);++i) ok=ok && p[i]==testMac[(i-6)%6];
  Serial.println(ok?"SELFTEST WOL PASS":"SELFTEST WOL FAIL");
  if(!ok) return;
  configured=strlen(HOME_API_TOKEN)>=32 && strcmp(HOME_API_TOKEN,"REPLACE_WITH_RANDOM_32_CHAR_TOKEN")!=0 &&
    strlen(HOME_SETUP_PASSWORD)>=8 && strcmp(HOME_SETUP_PASSWORD,"REPLACE_WITH_UNIQUE_SETUP_PASSWORD")!=0 &&
    home_agent::parseMac(HOME_TARGET_MAC,targetMac);
  if(!configured) { Serial.println("Configuration invalid; service disabled.");return; }
  monitorValid=targetIP.fromString(HOME_TARGET_IP) && HOME_TARGET_PORT>0 && HOME_TARGET_PORT<=65535;
  policy.setAuto(loadMode() && monitorValid);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  wm.setDebugOutput(false);
  wm.setConfigPortalTimeout(300);
  wm.setConnectTimeout(15);
  if(strlen(HOME_WIFI_SSID)>0) {
    WiFi.persistent(false); WiFi.begin(HOME_WIFI_SSID,HOME_WIFI_PASSWORD);
  } else {
    String name=String("HomeAgent-Setup-")+String(ESP.getChipId(),HEX);
    Serial.println(String("Provisioning network: ")+name);
    if(!wm.autoConnect(name.c_str(),HOME_SETUP_PASSWORD)) Serial.println("Setup expired; reset to retry.");
  }
  server.collectHeaders("Authorization");
  server.on("/health",HTTP_GET,health);
  server.on("/wake",HTTP_POST,wake);
  server.on("/mode",HTTP_POST,mode);
  server.onNotFound([](){server.send(404,"application/json","{\"error\":\"not_found\"}");});
}
void loop() {
  if(!configured) {delay(100);return;}
  if(WiFi.status()!=WL_CONNECTED) {
    if(serving) {server.stop();udp.stop();serving=false;}
    observation="unknown";policy.unknown();delay(50);return;
  }
  if(!serving) {
    server.begin();serving=true;lastProbe=millis();
    Serial.print("Home Agent IP: ");Serial.println(WiFi.localIP());
  }
  server.handleClient();
  uint32_t now=millis();
  if(monitorValid && uint32_t(now-lastProbe)>=15000) {
    lastProbe=now;
    WiFiClient probe;
    probe.setTimeout(500);
    bool online=probe.connect(targetIP,HOME_TARGET_PORT);
    probe.stop();
    observation=online?"reachable":"unreachable";
    policy.observe(online);
    if(policy.due(now) && (!hasSent || uint32_t(now-lastSent)>=3000)) {
      policy.attempted(now);
      Serial.println(sendMagic()?"AUTO packet sent":"AUTO packet failed");
    }
  }
  delay(5);
}
