#include "AreaFix.h"
#include <assert.h>
#include <stdio.h>
using namespace handheld;
static void feed(AreaFix &fix, const char *body, uint32_t now,
                 bool corrupt = false) {
  unsigned sum = 0;
  fix.read('$', now);
  for (auto p = body; *p; p++) {
    sum ^= *p;
    fix.read(*p, now);
  }
  char end[8];
  snprintf(end, sizeof(end), "*%02X\r\n", sum ^ unsigned(corrupt));
  for (auto p = end; *p; p++)
    fix.read(*p, now);
}
int main() {
  constexpr char helsinki[] =
      "GNGGA,120000,6010.2000,N,02456.4000,E,1,09,1.0,15,M,0,M,,";
  // App HeatCell.fromPosition(60.17,24.94) at 1/5/10/20 km.
  unsigned rows[] = {16604, 3320, 1660, 830}, cols[] = {11308, 2260, 1128, 562};
  AreaFix fix;
  uint8_t packet[40] = {'I', 'H', 1, 5};
  feed(fix, helsinki, 0);
  assert(!fix.encode(packet, "trail", 0));
  for (unsigned i = 0; i < 4; ++i) {
    fix.begin(i, 1);
    feed(fix, helsinki, 2, true);
    assert(fix.state == AreaFix::Seeking);
    feed(fix, helsinki, 3);
    assert(fix.state == AreaFix::Preview);
    assert(!fix.encode(packet, "", 4));
    assert(!fix.encode(packet, "12345678901234567", 4));
    assert(fix.encode(packet, "trail", 4) == 29);
    assert(packet[16] == 1 && packet[17] == i);
    assert(packet[18] + 256u * packet[19] == rows[i]);
    assert(packet[20] + 256u * packet[21] == cols[i]);
    assert(packet[22] == 1 && packet[23] == 5 &&
           !memcmp(packet + 24, "trail", 5));
    Heatmap map;
    packet[12] = 99;
    assert(map.observe(packet, 29, 5, 5));
    packet[12] = 1;
    packet[16] = 0;
    assert(map.observe(packet, 17, 6, 6));
    packet[12] = 100;
    packet[16] = 1;
    assert(!map.observe(packet, 29, 7, 5));
    assert(!map.observe(packet, 29, 7, 6));
    assert(map.observe(packet, 29, 8, 8));
    packet[12] = 0;
    packet[16] = 0;
    assert(map.observe(packet, 17, 8, 8));
    assert(!fix.encode(packet, "trail", 60003));
  }
  fix.begin(4, 1);
  assert(fix.state == AreaFix::Idle);
  fix.begin(0, 1);
  feed(fix, "GPGGA,1,6010.20,N,02456.40,E,0,0", 2);
  feed(fix, "GPGGA,1,6010.20,N,02456.40,E,6,0", 2);
  feed(fix, "GPGGA,1,6060.00,N,02456.40,E,1,0", 2);
  feed(fix, "GPGGA,1,9000.01,N,02456.40,E,1,0", 2);
  feed(fix, "GPGGA,1,6010.20,N,18000.01,E,1,0", 2);
  feed(fix, "GPGGA,1,6010.20,N,02456.40,Q,1,0", 2);
  feed(fix, "GPGGA,1,6010.20,N,02499.99999999,W,1,0", 2);
  assert(fix.state == AreaFix::Seeking);
  fix.read('$', 3);
  for (unsigned i = 0; i < 200; ++i)
    fix.read('x', 3);
  feed(fix, "GPGGA,1,9000.00,S,18000.00,W,2,08", 4);
  assert(fix.encode(packet, "trail", 4) == 29);
  assert(!(packet[18] | packet[19] | packet[20] | packet[21]));
  fix.cancel();
  assert(!fix.encode(packet, "trail", 5));
  fix.begin(1, 0xfffffff0u);
  assert(!fix.expire(119983) && fix.expire(119984));
  feed(fix, helsinki, 120000);
  assert(fix.state == AreaFix::Idle);
}
