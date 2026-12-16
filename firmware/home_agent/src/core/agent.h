#pragma once

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <WiFiManager.h>

#include "../monitor/icmp_probe.h"
#include "../monitor/home_monitor.h"
#include "../cloud/cloud_retry.h"
#include "../cloud/cloud_command.h"
#include "../cloud/internet_samples.h"
#include "../network/inventory.h"
#include "../ota/ota.h"
#include "../storage/settings_store.h"
#include "../wake/wake_policy.h"

namespace home_agent {

// Owns the firmware lifecycle and the state shared by its cooperative services.
class Agent {
 public:
  void setup();
  void loop();

 private:
#ifdef HOME_AGENT_HOST_TEST
  friend struct AgentNetworkTest;
  friend struct AgentCommandTest;
#endif

  // Boot and persistence.
  bool selfTest();
  void loadSettings();
  bool apply(Settings next, bool emergency = false);
  const char* persistSettings(Settings next, bool emergency);

  // Wi-Fi provisioning and connection lifecycle.
  void startStation();
  void openPortal();
  void checkSetupButton(uint32_t now);
  bool serviceNetwork();
  void stopServices();

  // PC monitoring and Wake-on-LAN.
  static uint32_t pack(IPAddress ip);
  static IPAddress unpack(uint32_t ip);
  bool localTarget(const Settings& s);
  bool sendMagic();
  int macIdentity(IPAddress ip);
  bool tcpProbe(IPAddress ip, uint16_t port);
  Observation probe();
  void monitor(uint32_t now);
  void monitorHome(uint32_t now);
  String monitoringJson();
  void serviceCloud(uint32_t now);
  void discoverNetwork(uint32_t now);
  void appendInventory(String& result);
  void executeCloudCommand(const CloudCommand& cmd);

  // Local HTTP API.
  bool authorized();
  void error(int status, const char* msg);
  bool requireAuth();
  void health();
  void wake();
  void mode();
  static bool parsePort(String s, uint16_t& out, bool optional);
  void configure();
  void registerRoutes();

  ESP8266WebServer server{80};
  WiFiUDP udp;
  WiFiManager wm;
  WakePolicy policy;
  SettingsStore store;
  Settings settings;
  Ota ota;
  IcmpProbe icmp;
  HomeMonitor homeMonitor;
  CloudRetry cloudRetry;
  bool cloudClockStarted = false;
  const char* cloudStatus = "disabled";
  InternetSamples internetSamples;
  Inventory inventory;
  char bootId[17] = {};
  const char* bootReason = "unknown";
  char cloudAckId[33] = {};
  const char* cloudAckResult = "";

  // Runtime readiness and network state.
  bool configured = false;
  bool serving = false;
  bool portal = false;
  uint32_t lastReconnect = 0;
  uint32_t reconnectDelay = 5000;
  uint32_t portalStart = 0;

  // Setup button.
  bool buttonDown = false;
  bool buttonLatched = false;
  uint32_t buttonStart = 0;

  // Monitoring and packet rate limit.
  bool hasSent = false;
  bool monitorValid = false;
  uint32_t lastSent = 0;
  uint32_t lastProbe = 0;
  const char* observation = "unknown";
  const char* lastResult = "none";

  // Configuration write rate limit and fault state.
  bool configWritten = false;
  bool storageFault = false;
  uint32_t lastWrite = 0;
};

}  // namespace home_agent
