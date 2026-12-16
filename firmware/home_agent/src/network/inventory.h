#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace home_agent {

inline bool inventoryPrivate(uint32_t ip) {
  return (ip & 0xff000000u) == 0x0a000000u || (ip & 0xfff00000u) == 0xac100000u ||
         (ip & 0xffff0000u) == 0xc0a80000u;
}

struct InventoryEntry {
  uint32_t ip;
  uint8_t mac[6];
  uint8_t evidence;  // 0 = ARP cache, 1 = ICMP response, 2 = self
  uint32_t at;
};

class Inventory {
 public:
  static constexpr size_t capacity = 6;

  bool configure(uint32_t own, uint32_t mask, uint32_t now) {
    if (own == own_ && mask == mask_) {
      return supported_;
    }

    own_ = own;
    mask_ = mask;
    network_ = own & mask;
    const uint32_t host = ~mask;
    // Accept the complete private LAN, never silently truncate it.
    supported_ = host >= 3 && host <= 1023 && !(host & (host + 1)) && inventoryPrivate(network_) &&
                 inventoryPrivate(network_ | host) && own != network_ && own != (network_ | host);
    cursor_ = 1;
    last_ = now;
    count_ = 0;
    return supported_;
  }

  uint32_t next(uint32_t now) {
    if (!supported_ || count_ == capacity || now - last_ < 1000) {
      return 0;
    }

    last_ = now;
    uint32_t candidate = network_ | cursor_;

    if (++cursor_ >= ~mask_) {
      cursor_ = 1;
    }

    return candidate;
  }

  bool record(uint32_t ip, const uint8_t* mac, uint8_t evidence, uint32_t now) {
    if (!supported_ || !mac || count_ == capacity || evidence > 2 || (ip & mask_) != network_ ||
        ip == network_ || ip == (network_ | ~mask_) || (mac[0] & 1) ||
        (evidence == 2 && ip != own_)) {
      return false;
    }

    uint8_t any = 0;

    for (size_t i = 0; i < 6; ++i) {
      any |= mac[i];
    }

    if (!any) {
      return false;
    }

    auto& item = entries_[count_++];
    item.ip = ip;
    memcpy(item.mac, mac, 6);
    item.evidence = evidence;
    item.at = now;
    return true;
  }

  size_t count() const {
    return count_;
  }

  const InventoryEntry& at(size_t i) const {
    return entries_[i];
  }

  void delivered() {
    count_ = 0;
  }

  bool supported() const {
    return supported_;
  }

  uint32_t network() const {
    return network_;
  }

  uint32_t mask() const {
    return mask_;
  }

  uint32_t own() const {
    return own_;
  }

  void reset() {
    own_ = 0;
    mask_ = 0;
    supported_ = false;
    count_ = 0;
  }

 private:
  InventoryEntry entries_[capacity] = {};
  size_t count_ = 0;
  uint32_t own_ = 0, mask_ = 0, network_ = 0, cursor_ = 1, last_ = 0;
  bool supported_ = false;
};
}  // namespace home_agent
