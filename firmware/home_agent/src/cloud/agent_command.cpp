#include "../core/agent.h"

namespace home_agent {

void Agent::executeCloudCommand(const CloudCommand& cmd) {
  if (!strcmp(cloudAckId, cmd.id)) {
    return;
  }

  memcpy(cloudAckId, cmd.id, sizeof(cloudAckId));
  cloudAckResult = "busy";

  if (ota.busy() || WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (cmd.action == CloudAction::Wake) {
    if (!localTarget(settings)) {
      cloudAckResult = "invalid_monitor";
    } else if (hasSent && static_cast<uint32_t>(millis() - lastSent) < 3000) {
      cloudAckResult = "rate_limited";
    } else {
      const bool sent = sendMagic();
      cloudAckResult = sent ? "packet_sent" : "send_failed";
      lastResult = sent ? "manual_packet_sent" : "send_failed";
    }

    return;
  }

  if (cmd.action != CloudAction::Auto && cmd.action != CloudAction::Manual) {
    return;
  }

  const bool automatic = cmd.action == CloudAction::Auto;

  if (automatic && !localTarget(settings)) {
    cloudAckResult = "invalid_monitor";
    return;
  }

  if (!automatic) {
    policy.setAuto(false);
  }

  Settings next = settings;
  next.automatic = automatic;
  const char* failure = persistSettings(next, !automatic);

  if (failure) {
    cloudAckResult =
        !strcmp(failure, "configuration_rate_limited") ? "rate_limited" : "persistence_failed";
    return;
  }

  policy.setAuto(automatic);
  cloudAckResult = "mode_persisted";
}
}  // namespace home_agent
