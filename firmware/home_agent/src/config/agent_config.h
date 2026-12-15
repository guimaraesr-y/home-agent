#pragma once

#if !defined(HOME_AGENT_HOST_TEST) && __has_include("../../config.local.h")
#include "../../config.local.h"
#else
#define HOME_WIFI_SSID ""
#define HOME_WIFI_PASSWORD ""
#define HOME_SETUP_PASSWORD ""
#define HOME_API_TOKEN ""
#define HOME_TARGET_MAC ""
#define HOME_TARGET_IP ""
#define HOME_TARGET_PORT 445
#define HOME_AUTO_DEFAULT false
#endif
#ifndef HOME_TARGET_ALT_PORT
#define HOME_TARGET_ALT_PORT 0
#endif

#ifndef HOME_MONITOR_TARGETS
#define HOME_MONITOR_TARGETS \
  {                          \
  }
#endif
