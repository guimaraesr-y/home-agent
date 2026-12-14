#define HOME_AGENT_HOST_TEST
#include "../firmware/home_agent/src/network/agent_network.cpp"  // NOLINT(build/include): single-TU SDK fakes
#include <cassert>

namespace home_agent {

struct AgentNetworkTest {
  static void run() {
    Agent agent;
    WiFi.connected = false;
    fakeMillis = 0;
    fakeButton = 0;
    agent.checkSetupButton(millis());
    fakeMillis = 2999;
    agent.checkSetupButton(millis());
    assert(!agent.portal);

    fakeMillis = 3001;
    agent.checkSetupButton(3000);
    assert(agent.portal && agent.wm.starts == 1);
    assert(agent.portalStart == 3001);
    assert(!agent.serviceNetwork());
    assert(agent.portal && agent.wm.stops == 0);

    fakeButton = 1;
    agent.checkSetupButton(millis());
    assert(!agent.buttonDown && !agent.buttonLatched);

    // After expiration, begin() itself advances the clock; do not reconnect twice.
    fakeMillis = agent.portalStart + 300000;
    const unsigned begins = WiFi.begins;
    assert(!agent.serviceNetwork());
    assert(!agent.portal && agent.wm.stops == 1);
    assert(WiFi.begins == begins + 1);
    assert(agent.reconnectDelay == 5000);

    fakeMillis = agent.lastReconnect + 5000;
    assert(!agent.serviceNetwork());
    assert(WiFi.begins == begins + 2 && agent.reconnectDelay == 10000);

    for (int i = 0; i < 4; ++i) {
      fakeMillis = agent.lastReconnect + agent.reconnectDelay;
      assert(!agent.serviceNetwork());
    }

    assert(agent.reconnectDelay == 60000);

    WiFi.connected = true;
    assert(agent.serviceNetwork());
    assert(agent.serving && agent.server.starts == 1);
    assert(agent.reconnectDelay == 5000);
    assert(agent.serviceNetwork() && agent.server.starts == 1);

    // Opening a portal stops services; successful provisioning resumes station.
    assert(agent.store.begin());
    agent.openPortal();
    assert(agent.portal && !agent.serving);
    assert(agent.server.stops == 1 && agent.udp.stops == 1);
    agent.wm.finishOnProcess = true;
    assert(agent.serviceNetwork());
    assert(!agent.portal && agent.serving && agent.server.starts == 2);

    WiFi.connected = false;
    assert(!agent.serviceNetwork());
    assert(!agent.serving && agent.server.stops == 2);

    // Unsigned arithmetic must still work across the 32-bit millis rollover.
    fakeMillis = UINT32_MAX - 100;
    agent.wm.finishOnProcess = false;
    agent.openPortal();
    fakeMillis = agent.portalStart + 299900;
    assert(!agent.serviceNetwork() && agent.portal);
    fakeMillis = agent.portalStart + 300000;
    assert(!agent.serviceNetwork() && !agent.portal);
  }
};

}  // namespace home_agent

int main() {
  home_agent::AgentNetworkTest::run();
}
