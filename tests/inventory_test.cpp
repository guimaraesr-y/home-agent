#include "../firmware/home_agent/src/network/inventory.h"
#include <cassert>

int main() {
  home_agent::Inventory inv;
  const uint8_t mac[] = {2, 1, 2, 3, 4, 5};
  const uint8_t multicast[] = {1, 2, 3, 4, 5, 6};
  const uint8_t empty[] = {0, 0, 0, 0, 0, 0};
  assert(!inv.configure(0, 0, 0));
  assert(!inv.configure(0x08080808, 0xffffff00, 0));
  assert(!inv.configure(0xc0a80300, 0xffffff00, 0));
  assert(!inv.configure(0xc0a803ff, 0xffffff00, 0));
  assert(!inv.configure(0xc0a80376, 0xffff0000, 0));
  assert(!inv.configure(0xc0a80376, 0xffffff01, 0));
  assert(inv.configure(0xc0a80376, 0xffffff00, 0));
  assert(inv.supported() && inv.network() == 0xc0a80300 && inv.mask() == 0xffffff00);
  assert(inv.own() == 0xc0a80376);
  assert(inv.next(999) == 0);

  for (uint32_t i = 1; i <= 255; ++i) {
    assert(inv.next(i * 1000) == 0xc0a80300 + (i == 255 ? 1 : i));
  }

  assert(!inv.record(0xc0a80401, mac, 1, 0));
  assert(!inv.record(0xc0a80300, mac, 1, 0));
  assert(!inv.record(0xc0a803ff, mac, 1, 0));
  assert(!inv.record(0xc0a80301, multicast, 1, 0));
  assert(!inv.record(0xc0a80301, empty, 1, 0));
  assert(!inv.record(0xc0a80301, nullptr, 1, 0));
  assert(!inv.record(0xc0a80301, mac, 3, 0));
  assert(!inv.record(0xc0a80301, mac, 2, 0));
  assert(inv.record(inv.own(), mac, 2, 255000));

  for (size_t i = 1; i < inv.capacity; ++i) {
    assert(inv.record(0xc0a80301, mac, 0, 255000));
  }

  assert(inv.count() == 6 && inv.at(0).evidence == 2 && inv.at(0).ip == inv.own());
  assert(!inv.record(0xc0a80301, mac, 1, 0) && !inv.next(256000));
  inv.delivered();
  assert(inv.count() == 0 && inv.next(256000) == 0xc0a80302);
  assert(inv.configure(0xc0a80376, 0xffffff00, 256001));
  assert(inv.configure(0x0a000001, 0xfffffc00, UINT32_MAX - 500));
  assert(inv.next(499) == 0x0a000001);
  inv.reset();
  assert(!inv.supported() && !inv.count() && !inv.next(2000));
  assert(home_agent::inventoryPrivate(0xac100001));
  assert(!home_agent::inventoryPrivate(0xac200001));
}
