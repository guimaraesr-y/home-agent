#pragma once

#include <stdint.h>
#include <string.h>

namespace home_agent {
enum class CloudAction {
  Invalid,
  Wake,
  Auto,
  Manual
};

struct CloudCommand {
  char id[33] = {};
  CloudAction action = CloudAction::Invalid;
  uint32_t expires = 0;
};

// A strict bounded wire format, not a general command interpreter.
inline bool parseCloudCommand(const char* value, uint32_t now, CloudCommand& out) {
  if (!value || strlen(value) < 39 || strlen(value) > 50 || value[32] != ':') {
    return false;
  }

  CloudCommand next;

  for (size_t i = 0; i < 32; ++i) {
    const char c = value[i];

    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
      return false;
    }

    next.id[i] = c;
  }

  const char* action = value + 33;
  const char* sep = strchr(action, ':');

  if (!sep) {
    return false;
  }

  const size_t len = sep - action;

  if (len == 4 && !strncmp(action, "wake", len)) {
    next.action = CloudAction::Wake;
  } else if (len == 4 && !strncmp(action, "auto", len)) {
    next.action = CloudAction::Auto;
  } else if (len == 6 && !strncmp(action, "manual", len)) {
    next.action = CloudAction::Manual;
  } else {
    return false;
  }

  const char* expiry = sep + 1;

  if (strlen(expiry) != 10) {
    return false;
  }

  uint64_t end = 0;

  for (; *expiry; ++expiry) {
    if (*expiry < '0' || *expiry > '9') {
      return false;
    }

    end = end * 10 + (*expiry - '0');
  }

  if (end <= now || end > static_cast<uint64_t>(now) + 120 || end > UINT32_MAX) {
    return false;
  }

  next.expires = static_cast<uint32_t>(end);
  out = next;
  return true;
}
}  // namespace home_agent
