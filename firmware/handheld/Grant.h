#pragma once
#include <stdint.h>
#include <string.h>
namespace handheld {
// All integer fields are little endian. The owner-provided identity window
// can only narrow the signed publisher interval. Labels are never endorsements.
struct Grant {
  uint8_t delegated = 0;
  uint8_t root[32]{}, interval[8]{}, signature[64]{}, identity[8]{};
  char label[33]{};
  static uint32_t read(const uint8_t *p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) |
           (uint32_t(p[3]) << 24);
  }
  bool valid() const {
    return delegated <= 1 && memchr(label, 0, sizeof(label)) &&
           (!delegated || (read(interval) < read(interval + 4) &&
                           read(identity) < read(identity + 4)));
  }
  bool permits(uint32_t now, uint32_t issued) const {
    if (!delegated)
      return true;
    return valid() && read(identity) <= now && now <= read(identity + 4) &&
           read(interval) <= now && now <= read(interval + 4) &&
           read(interval) <= issued && issued <= read(interval + 4);
  }
  template <class Verify> bool verify(const uint8_t *key, Verify check) const {
    constexpr char domain[] = "MioHere.publisher.v1";
    uint8_t message[sizeof(domain) + 72];
    memcpy(message, domain, sizeof(domain));
    memcpy(message + sizeof(domain), root, 32);
    memcpy(message + sizeof(domain) + 32, key, 32);
    memcpy(message + sizeof(domain) + 64, interval, 8);
    return delegated && valid() &&
           check(root, message, sizeof(message), signature);
  }
  template <class Verify>
  bool parse(const uint8_t *p, size_t size, uint32_t now, Verify check) {
    if (size < 146 || size > 177 || p[144] != size - 145 ||
        memchr(p + 145, 0, p[144]))
      return false;
    Grant next;
    next.delegated = 1;
    memcpy(next.root, p, 32);
    memcpy(next.interval, p + 64, 8);
    memcpy(next.signature, p + 72, 64);
    memcpy(next.identity, p + 136, 8);
    for (unsigned i = 0; i < p[144]; ++i)
      if (p[145 + i] < 32 || p[145 + i] == 127)
        return false;
    memcpy(next.label, p + 145, p[144]);
    if (!next.permits(now, now) || !next.verify(p + 32, check))
      return false;
    *this = next;
    return true;
  }
};
} // namespace handheld
