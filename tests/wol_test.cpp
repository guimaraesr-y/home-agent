#include "../firmware/home_agent/src/wake/wol.h"
#include <cassert>
#include <cstring>

int main() {
  uint8_t mac[6], packet[home_agent::kPacketSize];
  assert(home_agent::parseMac("02:12:34:ab:CD:ef", mac));
  const uint8_t expected[] = {2, 0x12, 0x34, 0xab, 0xcd, 0xef};
  assert(std::memcmp(mac, expected, 6) == 0);
  home_agent::magicPacket(mac, packet);

  for (size_t i = 0; i < 6; ++i) {
    assert(packet[i] == 255);
  }

  for (size_t i = 0; i < 16; ++i) {
    assert(std::memcmp(packet + 6 + i * 6, expected, 6) == 0);
  }

  const char* invalid[] = {nullptr,
                           "0",
                           "",
                           "02:12",
                           "02:12:34:ab:cd:eg",
                           "02-12-34-ab-cd-ef",
                           "02:12:34:ab:cd:ef0",
                           "00:00:00:00:00:00",
                           "ff:ff:ff:ff:ff:ff"};
  for (auto s : invalid) {
    assert(!home_agent::parseMac(s, mac));
    assert(std::memcmp(mac, expected, 6) == 0);
  }
}
