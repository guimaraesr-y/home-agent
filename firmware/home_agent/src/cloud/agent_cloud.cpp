#include "../core/agent.h"
#include "../config/agent_config.h"

#if __has_include("../../cloud.local.h")
#include "../../cloud.local.h"
#endif

#if defined(HOME_CLOUD_HOST) && defined(HOME_CLOUD_TOKEN) && defined(HOME_CLOUD_CA_PEM)
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <time.h>
#endif

namespace home_agent {

void Agent::serviceCloud(uint32_t now) {
#if defined(HOME_CLOUD_HOST) && defined(HOME_CLOUD_TOKEN) && defined(HOME_CLOUD_CA_PEM)
  if (ota.busy() || !cloudRetry.due(now)) {
    return;
  }

  // Opt-in only. Never use insecure TLS or reuse the local API token.
  if (strlen(HOME_CLOUD_TOKEN) < 32 || strlen(HOME_CLOUD_TOKEN) > 128 ||
      !strcmp(HOME_CLOUD_TOKEN, HOME_API_TOKEN)) {
    cloudStatus = "invalid_config";
    cloudRetry.completed(now, false);
    return;
  }

  if (!cloudClockStarted) {
    configTime(0, 0, "time.cloudflare.com", "pool.ntp.org");
    cloudClockStarted = true;
  }

  // Certificate validation requires a usable clock. Avoid TLS on low/fragmented heap.
  if (time(nullptr) < 1700000000) {
    cloudStatus = "waiting_clock";
    cloudRetry.completed(now, false);
    return;
  }

  if (ESP.getFreeHeap() < 32000 || ESP.getMaxFreeBlockSize() < 18000) {
    cloudStatus = "low_heap";
    cloudRetry.completed(now, false);
    return;
  }

  inventory.configure(pack(WiFi.localIP()), pack(WiFi.subnetMask()), now);
  String payload = monitoringJson();
  payload.remove(payload.length() - 1);
  appendInventory(payload);
  payload += "}";

  if (payload.length() > 2048) {
    cloudStatus = "invalid_payload";
    cloudRetry.completed(now, false);
    return;
  }

  CloudCommand command;
  bool success = false;
  bool accepted = false;
  {
    // The default receive buffer is retained; no assumption about peer MFLN.
    BearSSL::X509List trust(HOME_CLOUD_CA_PEM);
    BearSSL::WiFiClientSecure client;
    client.setTrustAnchors(&trust);
    client.setTimeout(4000);
    HTTPClient http;
    http.setTimeout(4000);
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    const String url = String("https://") + HOME_CLOUD_HOST + "/api/device/heartbeat";

    if (http.begin(client, url)) {
      const char* headers[] = {"X-Home-Command"};
      http.collectHeaders(headers, 1);
      http.setUserAgent("HomeAgent/0.5.0");
      http.addHeader("Content-Type", "application/json");
      http.addHeader("Authorization", String("Bearer ") + HOME_CLOUD_TOKEN);
      success = http.POST(payload) == 204;

      if (success) {
        accepted = parseCloudCommand(http.header("X-Home-Command").c_str(),
                                     static_cast<uint32_t>(time(nullptr)), command);
      }

      http.end();
    }

    client.stop();
  }

  if (success) {
    internetSamples.clear();
    inventory.delivered();
  } else if (WiFi.status() == WL_CONNECTED && icmp.ping(WiFi.gatewayIP()) &&
             !tcpProbe(IPAddress(1, 1, 1, 1), 443) && !tcpProbe(IPAddress(8, 8, 8, 8), 443)) {
    internetSamples.add(static_cast<uint32_t>(time(nullptr) / 60));
  }

  cloudStatus = success ? "connected" : "delivery_failed";
  cloudRetry.completed(millis(), success);

  if (accepted && command.expires > static_cast<uint32_t>(time(nullptr))) {
    executeCloudCommand(command);
  }
#else
  (void)now;
#endif
}

}  // namespace home_agent
