#include <initializer_list>
#include "T9Catalog.h"
#include <assert.h>
using namespace handheld;
int main() {
  static_assert(catalogCount == 1, "Use synthetic test directory");
  auto &entry = catalog[0];
  assert(!entry.current(199) && entry.current(200) && entry.current(800) &&
         !entry.current(801));
  Grant grant;
  // The Python compiler test independently verifies all signatures. This
  // check covers the grant wire layout and radio's exact record comparison.
  assert(
      grant.parse(entry.data, entry.size, 300, [](auto...) { return true; }));
  uint8_t key[32];
  memcpy(key, entry.data + 32, 32);
  assert(entry.endorses(grant, key, 300));
  assert(!entry.endorses(grant, key, 801));
  assert(!entry.endorses(Grant{}, key, 300));
  key[0] ^= 1;
  assert(!entry.endorses(grant, key, 300));
  key[0] ^= 1;
  for (auto field :
       {grant.root, grant.interval, grant.identity, grant.signature}) {
    field[0] ^= 1;
    assert(!entry.endorses(grant, key, 300));
    field[0] ^= 1;
  }
  grant.label[0] = 'Z';
  assert(!entry.endorses(grant, key, 300));
}
