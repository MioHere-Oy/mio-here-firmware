#pragma once
#include "Alerts.h"
namespace handheld {
struct Peer {
  uint16_t avatar = 0;
  Visits visits{};
  uint8_t key[32]{}, id[8]{}, hops = 0;
  char tag[17]{};
};

// Stable slots keep the selected row pinned even when other nodes arrive.
// Recency is a permutation, independent of network time and millis rollover.
template <unsigned N> class HeardNodes {
  static_assert(N > 1 && N < 256, "Need a replacement slot");
  Peer rows[N]{};
  uint8_t order[N]{};

public:
  unsigned count = 0;
  const Peer &operator[](unsigned i) const { return rows[i]; }
  Peer &hear(const uint8_t *key, const uint8_t *id, unsigned pinned = N) {
    unsigned slot = 0;
    while (slot < count && memcmp(rows[slot].key, key, 32))
      ++slot;
    if (slot == count) {
      if (count < N) {
        order[count] = count;
        ++count;
      } else
        slot = order[order[0] == pinned ? 1 : 0];
      rows[slot] = Peer{};
      rows[slot].hops = 255; // Keep unused slots zero-initialized in BSS.
      memcpy(rows[slot].key, key, 32);
      memcpy(rows[slot].id, id, 8);
    }
    unsigned at = 0;
    while (order[at] != slot)
      ++at;
    for (; at + 1 < count; ++at)
      order[at] = order[at + 1];
    order[at] = slot;
    return rows[slot];
  }
  // Channel messages name a node, but do not carry its public key.
  // Ambiguous or unknown identifiers must not start a private conversation.
  const Peer *lookup(const uint8_t *id) const {
    const Peer *match = nullptr;
    for (unsigned i = 0; i < count; ++i) {
      if (memcmp(rows[i].id, id, 8))
        continue;
      if (match)
        return nullptr;
      match = &rows[i];
    }
    return match;
  }
};
} // namespace handheld
