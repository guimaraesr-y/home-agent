#include "../firmware/home_agent/src/cloud/cloud_command.h"
#include <cassert>

int main() {
  using home_agent::CloudAction;
  using home_agent::CloudCommand;
  using home_agent::parseCloudCommand;
  CloudCommand c;
  const uint32_t now = 1800000000;
  assert(parseCloudCommand("0123456789abcdef0123456789abcdef:wake:1800000060", now, c));
  assert(c.action == CloudAction::Wake && c.expires == now + 60);
  assert(parseCloudCommand("0123456789abcdef0123456789abcdef:auto:1800000120", now, c));
  assert(c.action == CloudAction::Auto);
  assert(parseCloudCommand("0123456789abcdef0123456789abcdef:manual:1800000001", now, c));
  assert(c.action == CloudAction::Manual);
  assert(!parseCloudCommand(nullptr, now, c));
  assert(!parseCloudCommand("short", now, c));
  assert(!parseCloudCommand("0123456789abcdef0123456789abcdeg:wake:1800000060", now, c));
  assert(!parseCloudCommand("0123456789abcdef0123456789abcdef:wake!1800000060", now, c));
  assert(!parseCloudCommand("0123456789abcdef0123456789abcdef:shell:1800000060", now, c));
  assert(!parseCloudCommand("0123456789abcdef0123456789abcdef:wake:1", now, c));
  assert(!parseCloudCommand("0123456789abcdef0123456789abcdef:wake:18000000x0", now, c));
  assert(!parseCloudCommand("0123456789abcdef0123456789abcdef:wake:1800000000", now, c));
  assert(!parseCloudCommand("0123456789abcdef0123456789abcdef:wake:1800000121", now, c));
  assert(
      !parseCloudCommand("0123456789abcdef0123456789abcdef:wake:4294967296", UINT32_MAX - 10, c));
  assert(c.action == CloudAction::Manual);
}
