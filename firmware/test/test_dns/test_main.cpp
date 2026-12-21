#include "LocalDns.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace lamp;
constexpr char kLocal[] = "\006pardon\004home\004arpa";

static size_t query(DnsPacket& p, const char* name = kLocal, uint16_t type = 1) {
  memset(p, 0, sizeof(p));
  p[0] = 0xab;
  p[1] = 0xcd;
  p[2] = p[5] = 1;  // RD, tek soru
  const size_t n = strlen(name) + 1;
  assert(12 + n + 4 <= sizeof(p));
  memcpy(p + 12, name, n);
  p[12 + n] = type >> 8;
  p[13 + n] = type & 255;
  p[15 + n] = 1;  // IN
  return 16 + n;
}

static void localQueries() {
  DnsPacket p;
  constexpr uint8_t expected[] = {0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 10, 0, 4, 192, 168, 4, 1};
  for (const char* name : {kLocal, "\006PaRdOn\004HOME\004ArPa"}) {
    const size_t n = query(p, name);
    assert(dnsReply(p, n) == n + sizeof(expected));
    assert(p[0] == 0xab && p[1] == 0xcd && p[2] == 0x85 && p[3] == 0 && p[7] == 1);
    assert(memcmp(p + 12, name, strlen(name) + 1) == 0);
    assert(memcmp(p + n, expected, sizeof(expected)) == 0);
  }

  const size_t n = query(p);
  p[2] = 0;   // RD yok
  p[11] = 1;  // EDNS OPT
  p[n + 2] = 41;
  p[n + 3] = 4;
  assert(dnsReply(p, n + 11) == n + sizeof(expected));
  assert(p[2] == 0x84 && !p[11] && memcmp(p + n, expected, sizeof(expected)) == 0);

  for (int type : {28, 65, 257}) {  // AAAA, HTTPS, CAA
    const size_t len = query(p, kLocal, type);
    assert(dnsReply(p, len) == len && p[3] == 0 && p[7] == 0);
  }
}

static void externalQueries() {
  DnsPacket p;
  for (const char* name : {"\007captive\005apple\003com", "\006pardon\004home\004arpa\003net",
                           "\003www\006pardon\004home\004arpa", "\006pardon\004home\004arpb"}) {
    const size_t n = query(p, name);
    assert(dnsReply(p, n) == n);
    assert(p[2] == 0x81 && p[3] == 5 && p[7] == 0);
  }
}

static void invalidQueries() {
  DnsPacket p;
  const size_t n = query(p);
  for (size_t len = 0; len < n; ++len) assert(dnsReply(p, len) == 0);
  assert(dnsReply(p, sizeof(p) + 1) == 0);
  for (int flags : {0x80, 0x08, 0x02}) {
    query(p);
    p[2] = flags;
    assert(dnsReply(p, n) == 0);
  }
  for (int i : {3, 4, 5, 6, 7, 8, 9, int(n - 1)}) {
    query(p);
    p[i] = 2;
    assert(dnsReply(p, n) == 0);
  }
  for (int label : {63, 64, 192, 255}) {
    query(p);
    p[12] = label;
    assert(dnsReply(p, n) == 0);
  }
  // Dört adet 63 baytlık etiket toplamda 255 bayt sınırını aşar.
  query(p);
  memset(p + 12, 'a', 256);
  for (size_t pos = 12; pos < 268; pos += 64) p[pos] = 63;
  p[270] = p[272] = 1;
  assert(dnsReply(p, 273) == 0);
}

int main() {
  localQueries();
  externalQueries();
  invalidQueries();
  std::puts("Yerel DNS testleri geçti.");
}
