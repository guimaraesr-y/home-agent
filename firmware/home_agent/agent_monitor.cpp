#include "agent.h"

#include <lwip/etharp.h>

#include "wol.h"

namespace home_agent {

uint32_t Agent::pack(IPAddress ip) {
  return static_cast<uint32_t>(ip[0]) << 24 | static_cast<uint32_t>(ip[1]) << 16 |
         static_cast<uint32_t>(ip[2]) << 8 | ip[3];
}

IPAddress Agent::unpack(uint32_t ip) {
  return IPAddress(ip >> 24, ip >> 16, ip >> 8, ip);
}

bool Agent::localTarget(const Settings& s) {
  const uint32_t own = pack(WiFi.localIP());
  const uint32_t mask = pack(WiFi.subnetMask());
  return validTarget(s) && mask && ((own & mask) == (s.ip & mask)) && s.ip != own &&
         s.ip != (own & mask) && s.ip != ((own & mask) | ~mask) && s.ip != pack(WiFi.gatewayIP());
}

bool Agent::sendMagic() {
  if (WiFi.status() != WL_CONNECTED || !validTarget(settings)) {
    return false;
  }

  uint8_t packet[kPacketSize];
  magicPacket(settings.mac, packet);
  const IPAddress ip = WiFi.localIP();
  const IPAddress mask = WiFi.subnetMask();
  IPAddress broadcast;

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
int Agent::macIdentity(IPAddress ip) {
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

bool Agent::tcpProbe(IPAddress ip, uint16_t port) {
  if (!port) {
    return false;
  }

  WiFiClient c;
  c.setTimeout(350);
  bool ok = c.connect(ip, port);
  c.stop();
  return ok;
}

Observation Agent::probe() {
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

void Agent::monitor(uint32_t now) {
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
}

}  // namespace home_agent
