#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace lamp {

// Başlık, en uzun alan adı, tür/sınıf ve tek IPv4 yanıtı.
using DnsPacket = uint8_t[12 + 255 + 4 + 16];

// Tek, sıkıştırılmamış IN sorusu. Cevabı aynı tampona yaz, geçersiz
// sorularda 0 döndür. Dış adlara (internet denetimleri dahil) REFUSED ver.
inline size_t dnsReply(DnsPacket& packet, size_t length) {
  constexpr char name[] = "\006pardon\004home\004arpa";
  // Soru adına işaretçi, A, IN, TTL 10 saniye, 4 bayt, AP adresi.
  constexpr uint8_t answer[] = {0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 10, 0, 4, 192, 168, 4, 1};
  if (length < 17 || length > sizeof(packet) || (packet[2] & 0xfe) ||
      (packet[3] & 0xcf) || packet[4] || packet[5] != 1 ||
      packet[6] || packet[7] || packet[8] || packet[9]) return 0;

  size_t end = 12;
  while (end + 5 <= length && packet[end]) {
    if (packet[end] > 63) return 0;
    end += 1 + packet[end];
  }
  if (end + 5 > length || end >= 12 + 255 || packet[end + 3] || packet[end + 4] != 1) return 0;
  bool local = end == 12 + sizeof(name) - 1;
  for (size_t i = 0; local && i < sizeof(name) - 1; ++i) {
    uint8_t c = packet[12 + i];
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    local = c == name[i];
  }
  const bool ipv4 = local && packet[end + 1] == 0 && packet[end + 2] == 1;
  packet[2] = (packet[2] & 1) | (local ? 0x84 : 0x80);
  packet[3] = local ? 0 : 5;
  packet[7] = ipv4;
  packet[10] = packet[11] = 0;  // EDNS gibi ek kayıtları yansıtma.
  end += 5;
  if (!ipv4) return end;
  memcpy(packet + end, answer, sizeof(answer));
  return end + sizeof(answer);
}

}  // namespace lamp
