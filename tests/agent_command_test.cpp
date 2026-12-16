#define HOME_AGENT_HOST_TEST
#include "../firmware/home_agent/src/cloud/agent_command.cpp"  // NOLINT(build/include): single-TU SDK fakes
#include <cassert>

namespace home_agent {
namespace {
bool targetValid = true;
bool sendOk = true;
unsigned sends = 0;
unsigned writes = 0;
const char* persistError = nullptr;
}  // namespace

bool Agent::localTarget(const Settings&) {
  return targetValid;
}

bool Agent::sendMagic() {
  ++sends;

  if (sendOk) {
    hasSent = true;
    lastSent = millis();
  }

  return sendOk;
}

const char* Agent::persistSettings(Settings next, bool emergency) {
  ++writes;
  assert(emergency == !next.automatic);

  if (persistError) {
    if (!strcmp(persistError, "persistence_failed")) {
      policy.setAuto(false);
    }

    return persistError;
  }

  settings = next;
  return nullptr;
}

struct AgentCommandTest {
  static void run() {
    Agent agent;
    CloudCommand command;
    unsigned id = 0;
    const auto execute = [&](CloudAction action, const char* expected) {
      snprintf(command.id, sizeof(command.id), "%032x", ++id);
      command.action = action;
      agent.executeCloudCommand(command);
      assert(!strcmp(agent.cloudAckResult, expected));
      assert(!strcmp(agent.cloudAckId, command.id));
    };
    WiFi.connected = false;
    execute(CloudAction::Wake, "busy");
    assert(!sends);
    WiFi.connected = true;
    targetValid = false;
    execute(CloudAction::Wake, "invalid_monitor");
    execute(CloudAction::Auto, "invalid_monitor");
    assert(!sends && !writes);
    targetValid = true;
    execute(CloudAction::Wake, "packet_sent");
    assert(sends == 1 && !strcmp(agent.lastResult, "manual_packet_sent"));
    agent.executeCloudCommand(command);
    assert(sends == 1);
    fakeMillis += 2999;
    execute(CloudAction::Wake, "rate_limited");
    fakeMillis += 1;
    sendOk = false;
    execute(CloudAction::Wake, "send_failed");
    assert(sends == 2 && !strcmp(agent.lastResult, "send_failed"));
    execute(CloudAction::Invalid, "busy");
    execute(CloudAction::Auto, "mode_persisted");
    assert(agent.policy.enabled() && agent.settings.automatic && writes == 1);
    execute(CloudAction::Manual, "mode_persisted");
    assert(!agent.policy.enabled() && !agent.settings.automatic && writes == 2);
    persistError = "configuration_rate_limited";
    execute(CloudAction::Auto, "rate_limited");
    assert(!agent.policy.enabled());
    persistError = nullptr;
    execute(CloudAction::Auto, "mode_persisted");
    persistError = "persistence_failed";
    execute(CloudAction::Manual, "persistence_failed");
    assert(!agent.policy.enabled());
    agent.executeCloudCommand(command);
    assert(writes == 5);
  }
};
}  // namespace home_agent

int main() {
  home_agent::AgentCommandTest::run();
}
