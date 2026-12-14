#include "../firmware/home_agent/src/cloud/cloud_retry.h"
#include <cassert>

int main() {
  home_agent::CloudRetry r;
  assert(!r.due(29999));
  assert(r.due(30000));
  r.completed(30000, false);
  assert(!r.due(89999));
  assert(r.due(90000));
  r.completed(90000, false);
  assert(r.due(210000));
  r.completed(210000, false);
  assert(r.due(450000));
  r.completed(450000, false);
  assert(!r.due(749999));
  assert(r.due(750000));
  r.completed(750000, false);
  assert(r.due(1050000));
  r.completed(UINT32_MAX - 10000, true);
  assert(!r.due(19998));
  assert(r.due(19999));
}
