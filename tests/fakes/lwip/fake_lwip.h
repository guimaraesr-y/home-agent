#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <vector>

using u8_t = uint8_t;
using ip_addr_t = uint32_t;

#define IP_ADDR4(addr, a, b, c, d)                                                 \
  (*(addr) = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) | \
             (static_cast<uint32_t>(c) << 8) | (d))

constexpr int IP_PROTO_ICMP = 1, PBUF_IP = 0, PBUF_RAM = 0, ERR_OK = 0, ICMP_ECHO = 8, ICMP_ER = 0;

struct icmp_echo_hdr {
  uint8_t type = 0, code = 0;
  uint16_t chksum = 0, id = 0, seqno = 0;
};

#define ICMPH_TYPE_SET(h, v) ((h)->type = (v))
#define ICMPH_CODE_SET(h, v) ((h)->code = (v))
#define ICMPH_TYPE(h) ((h)->type)
#define ICMPH_CODE(h) ((h)->code)

inline uint16_t lwip_htons(uint16_t v) {
  return (v >> 8) | (v << 8);
}

inline bool ip_addr_cmp(const ip_addr_t* a, const ip_addr_t* b) {
  return *a == *b;
}

inline uint16_t inet_chksum(const void*, size_t) {
  return 0;
}

struct pbuf {
  std::vector<uint8_t> bytes;
};
struct raw_pcb;
using Receive = u8_t (*)(void*, raw_pcb*, pbuf*, const ip_addr_t*);

struct raw_pcb {
  Receive cb = nullptr;
  void* arg = nullptr;
};

enum class Reply {
  Good,
  None,
  WrongSource,
  Empty,
  NotIPv4,
  ShortHeader,
  ShortEcho,
  WrongType,
  WrongCode,
  WrongId,
  WrongSequence
};

struct FakeLwip {
  bool noPcb = false, noBuffer = false, failTake = false, failSend = false;
  unsigned livePcb = 0, liveBuffers = 0, sent = 0;
  Reply reply = Reply::Good;
} lwip;

inline raw_pcb* raw_new(int) {
  if (lwip.noPcb) {
    return nullptr;
  }
  ++lwip.livePcb;
  return new raw_pcb;
}

inline void raw_recv(raw_pcb* pcb, Receive cb, void* arg) {
  pcb->cb = cb;
  pcb->arg = arg;
}

inline void raw_remove(raw_pcb* pcb) {
  --lwip.livePcb;
  delete pcb;
}

inline pbuf* pbuf_alloc(int, size_t n, int) {
  if (lwip.noBuffer) {
    return nullptr;
  }

  auto p = new pbuf;
  p->bytes.resize(n);
  ++lwip.liveBuffers;
  return p;
}

inline void pbuf_free(pbuf* p) {
  --lwip.liveBuffers;
  delete p;
}

inline int pbuf_take(pbuf* p, const void* data, size_t n) {
  if (lwip.failTake || n > p->bytes.size()) {
    return -1;
  }

  memcpy(p->bytes.data(), data, n);
  return ERR_OK;
}

inline uint16_t pbuf_copy_partial(pbuf* p, void* dst, uint16_t n, uint16_t offset) {
  if (offset >= p->bytes.size()) {
    return 0;
  }

  size_t count = p->bytes.size() - offset;

  if (count > n) {
    count = n;
  }

  memcpy(dst, p->bytes.data() + offset, count);
  return count;
}

inline int raw_sendto(raw_pcb* pcb, pbuf* p, const ip_addr_t* ip) {
  if (lwip.failSend) {
    return -1;
  }
  ++lwip.sent;

  if (lwip.reply == Reply::None) {
    return ERR_OK;
  }

  icmp_echo_hdr echo;
  memcpy(&echo, p->bytes.data(), sizeof(echo));
  echo.type = ICMP_ER;
  ip_addr_t source = *ip;
  auto reply = new pbuf;
  ++lwip.liveBuffers;
  reply->bytes.resize(20 + sizeof(echo));
  reply->bytes[0] = 0x45;

  switch (lwip.reply) {
    case Reply::WrongSource:
      source ^= 1;
      break;
    case Reply::NotIPv4:
      reply->bytes[0] = 0x65;
      break;
    case Reply::ShortHeader:
      reply->bytes[0] = 0x44;
      break;
    case Reply::WrongType:
      echo.type = ICMP_ECHO;
      break;
    case Reply::WrongCode:
      echo.code = 1;
      break;
    case Reply::WrongId:
      echo.id ^= 1;
      break;
    case Reply::WrongSequence:
      echo.seqno ^= 1;
      break;
    default:
      break;
  }

  memcpy(reply->bytes.data() + 20, &echo, sizeof(echo));

  if (lwip.reply == Reply::Empty) {
    reply->bytes.clear();
  }

  if (lwip.reply == Reply::ShortEcho) {
    reply->bytes.resize(21);
  }

  if (!pcb->cb(pcb->arg, pcb, reply, &source)) {
    pbuf_free(reply);
  }

  return ERR_OK;
}
