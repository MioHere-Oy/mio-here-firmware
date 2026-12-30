#pragma once
#include "HeardNodes.h"
#include "Preferences.h"
#include "Ui.h"
namespace handheld {
// Project the heard cache by Tag. A stable full key, never a short ID or
// a filtered list position, determines which peer an action targets.
template <unsigned N> class TagNodes {
  uint8_t key[32]{};
  bool selected = false;

public:
  unsigned slot = N, position = 0, count = 0;
  void reset() {
    selected = false;
    slot = N;
    position = count = 0;
  }
  bool refresh(const HeardNodes<N> &peers, const Preferences &prefs,
               const char *tag, Key action = Key::None) {
    uint8_t entries[N];
    count = position = 0;
    slot = N;
    bool found = false;
    for (unsigned i = 0; i < peers.count; ++i) {
      auto &p = peers[i];
      if (prefs.ignores(p.id) || !p.visits.contains(tag))
        continue;
      if (selected && !memcmp(key, p.key, 32)) {
        position = count;
        found = true;
      }
      entries[count++] = i;
    }
    if (!count || (selected && !found)) {
      selected = false;
      return false;
    }
    if (!selected && action != Key::None)
      return false;
    move(position, count, action);
    slot = entries[position];
    memcpy(key, peers[slot].key, 32);
    selected = true;
    return true;
  }
};
} // namespace handheld
