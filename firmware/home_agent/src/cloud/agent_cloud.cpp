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

  const String payload = monitoringJson();

  if (payload.length() > 1024) {
    cloudStatus = "invalid_payload";
    cloudRetry.completed(now, false);
    return;
  }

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
  bool success = false;

  if (http.begin(client, url)) {
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", String("Bearer ") + HOME_CLOUD_TOKEN);
    success = http.POST(payload) == 204;
    http.end();
  }

  client.stop();
  cloudStatus = success ? "connected" : "delivery_failed";
  cloudRetry.completed(millis(), success);
#else
  (void)now;
#endif
}

}  // namespace home_agent
