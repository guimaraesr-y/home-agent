#include "../core/agent.h"
#include "../config/agent_config.h"

namespace home_agent {
namespace {
const MonitorTarget targets[4] = HOME_MONITOR_TARGETS;

bool usableTarget(size_t index) {
  const auto& target = targets[index];

  if (!validMonitorId(target.id) || !target.ip) {
    return false;
  }

  for (size_t i = 0; i < index; ++i) {
    if (targets[i].id && !strcmp(targets[i].id, target.id)) {
      return false;
    }
  }

  return true;
}
}  // namespace

void Agent::monitorHome(uint32_t now) {
  if (ota.busy()) {
    return;
  }

  const int slot = homeMonitor.due(now);

  if (slot < 0) {
    return;
  }

  IPAddress ip = WiFi.gatewayIP();
  uint16_t port = 0;

  if (slot > 0) {
    const size_t index = slot - 1;

    if (!usableTarget(index)) {
      return;
    }

    if (!ip.fromString(targets[index].ip)) {
      homeMonitor.record(slot, HomeState::Invalid, millis());
      return;
    }

    port = targets[index].port;
  }

  if (!validMonitorIp(pack(ip), pack(WiFi.localIP()), pack(WiFi.subnetMask()))) {
    homeMonitor.record(slot, HomeState::Invalid, millis());
    return;
  }

  const bool responding = port ? tcpProbe(ip, port) : icmp.ping(ip);
  const HomeState state = WiFi.status() != WL_CONNECTED
                              ? HomeState::Unknown
                              : (responding ? HomeState::Reachable : HomeState::Unreachable);
  homeMonitor.record(slot, state, millis());
}

String Agent::monitoringJson() {
  const uint32_t now = millis();
  String result = String("{\"version\":\"0.4.1\",\"uptime_ms\":") + String(now) +
                  ",\"rssi\":" + String(WiFi.RSSI()) +
                  ",\"free_heap\":" + String(ESP.getFreeHeap()) + ",\"mode\":\"" +
                  (policy.enabled() ? "auto" : "manual") + "\",\"pc_observation\":\"" +
                  observation + "\",\"gateway\":\"" + homeStateName(homeMonitor.state(0, now)) +
                  "\",\"targets\":[";
  bool first = true;

  for (size_t i = 0; i < 4; ++i) {
    if (!usableTarget(i)) {
      continue;
    }

    if (!first) {
      result += ",";
    }

    first = false;
    result += String("{\"id\":\"") + targets[i].id + "\",\"state\":\"" +
              homeStateName(homeMonitor.state(i + 1, now)) +
              "\",\"age_ms\":" + String(homeMonitor.age(i + 1, now)) + "}";
  }

  result += String("],\"cloud_status\":\"") + cloudStatus + "\",\"control\":true";

  if (cloudAckId[0]) {
    result +=
        String(",\"ack\":{\"id\":\"") + cloudAckId + "\",\"result\":\"" + cloudAckResult + "\"}";
  }

  result += String(",\"boot_id\":\"") + bootId + "\",\"reset_reason\":\"" + bootReason + "\"";
  result += ",\"internet_failures\":[";

  for (size_t i = 0; i < internetSamples.count(); ++i) {
    if (i) {
      result += ",";
    }

    result += String(internetSamples.at(i));
  }

  result += "]}";
  return result;
}
}  // namespace home_agent
