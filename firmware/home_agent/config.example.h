#pragma once
#define HOME_WIFI_SSID ""
#define HOME_WIFI_PASSWORD ""
#define HOME_SETUP_PASSWORD "REPLACE_WITH_UNIQUE_SETUP_PASSWORD"
#define HOME_API_TOKEN "REPLACE_WITH_RANDOM_32_CHAR_TOKEN"
#define HOME_TARGET_MAC "00:00:00:00:00:00"
#define HOME_TARGET_IP "192.168.1.100"
#define HOME_TARGET_PORT 445
#define HOME_TARGET_ALT_PORT 0
#define HOME_AUTO_DEFAULT false

// Up to four explicit LAN targets: {id, IP, TCP port (0 = ICMP)}.
#define HOME_MONITOR_TARGETS \
  {                          \
  }
// Example: #define HOME_MONITOR_TARGETS {{"nas", "192.168.1.20", 443}}
