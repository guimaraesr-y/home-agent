#pragma once

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <lwip/raw.h>
#include <lwip/icmp.h>
#include <lwip/inet_chksum.h>
#include <lwip/pbuf.h>

namespace home_agent {

class IcmpProbe {
 public:
  bool ping(IPAddress ip, uint32_t timeoutMs = 350) {
    if (WiFi.status() != WL_CONNECTED) {
      return false;
    }

    IP_ADDR4(&address_, ip[0], ip[1], ip[2], ip[3]);
    id_ = static_cast<uint16_t>(ESP.getChipId());
    seq_ = ++sequence_;
    received_ = false;

    raw_pcb* pcb = raw_new(IP_PROTO_ICMP);

    if (!pcb) {
      return false;
    }

    raw_recv(pcb, receive, this);

    icmp_echo_hdr echo = {};
    ICMPH_TYPE_SET(&echo, ICMP_ECHO);
    ICMPH_CODE_SET(&echo, 0);
    echo.id = lwip_htons(id_);
    echo.seqno = lwip_htons(seq_);
    echo.chksum = inet_chksum(&echo, sizeof(echo));

    pbuf* p = pbuf_alloc(PBUF_IP, sizeof(echo), PBUF_RAM);
    bool sent = false;

    if (p) {
      if (pbuf_take(p, &echo, sizeof(echo)) == ERR_OK) {
        sent = raw_sendto(pcb, p, &address_) == ERR_OK;
      }

      pbuf_free(p);
    }

    uint32_t start = millis();

    while (sent && !received_ && WiFi.status() == WL_CONNECTED &&
           static_cast<uint32_t>(millis() - start) < timeoutMs) {
      delay(5);
    }

    raw_remove(pcb);
    return received_;
  }

 private:
  static u8_t receive(void* arg, raw_pcb*, pbuf* p, const ip_addr_t* src) {
    auto self = static_cast<IcmpProbe*>(arg);

    if (!ip_addr_cmp(src, &self->address_)) {
      return 0;
    }

    uint8_t first = 0;

    if (pbuf_copy_partial(p, &first, 1, 0) != 1 || (first >> 4) != 4) {
      return 0;
    }

    uint16_t offset = static_cast<uint16_t>(first & 15) * 4;

    if (offset < 20) {
      return 0;
    }

    icmp_echo_hdr echo;

    if (pbuf_copy_partial(p, &echo, sizeof(echo), offset) != sizeof(echo)) {
      return 0;
    }

    if (ICMPH_TYPE(&echo) != ICMP_ER || ICMPH_CODE(&echo) != 0 ||
        echo.id != lwip_htons(self->id_) || echo.seqno != lwip_htons(self->seq_)) {
      return 0;
    }

    self->received_ = true;
    pbuf_free(p);
    return 1;
  }

  ip_addr_t address_{};
  uint16_t id_ = 0;
  uint16_t seq_ = 0;
  uint16_t sequence_ = 0;
  volatile bool received_ = false;
};
}  // namespace home_agent
