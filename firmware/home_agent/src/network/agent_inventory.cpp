#include "../core/agent.h"

#include <lwip/etharp.h>

namespace home_agent {

void Agent::discoverNetwork(uint32_t now) {
  if (ota.busy() || ESP.getFreeHeap() < 32000) {
    return;
  }

  if (!inventory.configure(pack(WiFi.localIP()), pack(WiFi.subnetMask()), now)) {
    return;
  }

  const uint32_t candidate = inventory.next(now);

  if (!candidate) {
    return;
  }

  uint8_t mac[6] = {};

  if (candidate == inventory.own()) {
    WiFi.macAddress(mac);
    inventory.record(candidate, mac, 2, millis());
    return;
  }

  const IPAddress ip = unpack(candidate);
  const bool replied = icmp.ping(ip, 150);

  if (WiFi.status() != WL_CONNECTED || pack(WiFi.localIP()) != inventory.own() ||
      pack(WiFi.subnetMask()) != inventory.mask()) {
    return;
  }

  ip4_addr_t addr, own;
  const IPAddress local = WiFi.localIP();
  IP4_ADDR(&addr, ip[0], ip[1], ip[2], ip[3]);
  IP4_ADDR(&own, local[0], local[1], local[2], local[3]);

  for (netif* n = netif_list; n; n = n->next) {
    if (!ip4_addr_cmp(netif_ip4_addr(n), &own)) {
      continue;
    }

    struct eth_addr* eth = nullptr;
    const ip4_addr_t* found = nullptr;

    if (etharp_find_addr(n, &addr, &eth, &found) >= 0 && eth) {
      inventory.record(candidate, eth->addr, replied ? 1 : 0, millis());
    }

    break;
  }
}

void Agent::appendInventory(String& result) {
  result += ",\"inventory\":{";
  result += String("\"supported\":") + (inventory.supported() ? "true" : "false");

  if (inventory.supported()) {
    result += String(",\"network\":") + String(inventory.network()) +
              ",\"mask\":" + String(inventory.mask()) + ",\"own\":" + String(inventory.own()) +
              ",\"gateway\":" + String(pack(WiFi.gatewayIP())) + ",\"pc\":" + String(settings.ip);
  }

  result += ",\"devices\":[";
  const uint32_t now = millis();
  bool first = true;

  for (size_t i = 0; i < inventory.count(); ++i) {
    const auto& entry = inventory.at(i);
    const uint32_t age = now - entry.at;

    if (age > 1800000) {
      continue;
    }

    char mac[13];
    snprintf(mac, sizeof(mac), "%02x%02x%02x%02x%02x%02x", entry.mac[0], entry.mac[1], entry.mac[2],
             entry.mac[3], entry.mac[4], entry.mac[5]);
    if (!first) {
      result += ",";
    }

    first = false;
    result += String("[") + String(entry.ip) + ",\"" + mac + "\"," + String(entry.evidence) + "," +
              String(age) + "]";
  }

  result += "]}";
}
}  // namespace home_agent
