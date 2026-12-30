#pragma once
#include "Grant.h"
namespace handheld {
// Immutable public entries verified against the build's pinned issuer.
// Incoming labels and bare keys never confer an endorsement.
struct DirectoryEntry {
  const uint8_t *data;
  size_t size;
  uint32_t start, end;
  const char *description;
  bool current(uint32_t now) const {
    if (!data || size < 146 || size > 177 || size != 145u + data[144])
      return false;
    return start <= now && now <= end && Grant::read(data + 64) <= now &&
           now <= Grant::read(data + 68) && Grant::read(data + 136) <= now &&
           now <= Grant::read(data + 140);
  }
  void name(char (&dest)[33]) const {
    memcpy(dest, data + 145, data[144]);
    dest[data[144]] = 0;
  }
  bool endorses(const Grant &g, const uint8_t *publisher, uint32_t now) const {
    return current(now) && g.delegated == 1 && g.valid() &&
           !memcmp(data, g.root, 32) && !memcmp(data + 32, publisher, 32) &&
           !memcmp(data + 64, g.interval, 8) &&
           !memcmp(data + 72, g.signature, 64) &&
           !memcmp(data + 136, g.identity, 8) && strlen(g.label) == data[144] &&
           !memcmp(data + 145, g.label, data[144]);
  }
};
} // namespace handheld
