#pragma once
#include "Contacts.h"
#include "HeardNodes.h"
namespace handheld {
// The native one-byte sender hint only selects candidates. MeshCore retains
// the full-key shared-secret and message authentication checks.
template <unsigned N, class Known>
unsigned collectKeys(const HeardNodes<N> &heard, const Contacts &saved,
                     const uint8_t *self, uint8_t hint, uint8_t (*dest)[32],
                     unsigned capacity, Known known) {
  unsigned used = 0;
  auto consider = [&](const uint8_t *key) {
    if (used >= capacity || key[0] != hint || !memcmp(key, self, 32))
      return;
    for (unsigned i = 0; i < used; ++i)
      if (!memcmp(dest[i], key, 32))
        return;
    if (known(key))
      return;
    memcpy(dest[used++], key, 32);
  };
  for (unsigned i = 0; i < saved.count && used < capacity; ++i)
    consider(saved.entries[i].key);
  for (unsigned i = 0; i < heard.count && used < capacity; ++i)
    consider(heard[i].key);
  return used;
}
} // namespace handheld
