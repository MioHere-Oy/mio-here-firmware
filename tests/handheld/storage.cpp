#include "StoredOptions.h"
#include <assert.h>
using namespace handheld;
int main() {
  struct Original {
    uint8_t version = 0x81;
    Preferences options{};
    uint8_t count = 1;
    uint8_t keys[8][32]{};
    uint8_t checksum[32]{};
  } old;
  uint8_t id[8] = {42};
  old.options.toggleIgnore(id);
  old.options.toggleShare("trail");
  old.keys[0][31] = 7;
  ihere::security::Sha256::digest(reinterpret_cast<const uint8_t *>(&old),
                                  offsetof(Original, checksum), old.checksum);
  StoredOptions record;
  memcpy(&record, &old, sizeof(old));
  Preferences prefs;
  Feeds feeds;
  bool fi = false;
  assert(record.decode(sizeof(old), prefs, feeds, fi));
  assert(fi && prefs.shares("trail") && prefs.ignores(id));
  assert(feeds.count == 1 && feeds.sources[0].key[31] == 7);
  assert(record.alerts.mask("trail") == Alerts::Message);
  assert(record.alerts.set("trail", 0));
  record.reasons.rows[0].kind = Reasons::Other;
  memcpy(record.reasons.rows[0].note, "custom", 7);
  record.encode(prefs, feeds, fi);
  record.setAvatar(1849);
  record.encode(prefs, feeds, fi);
  StoredOptions v3 = record;
  v3.version = 0x83;
  v3.hash(reinterpret_cast<uint8_t *>(&v3) + offsetof(StoredOptions, grants),
          offsetof(StoredOptions, grants));
  assert(v3.decode(offsetof(StoredOptions, grants) + 32, prefs, feeds, fi));
  assert(v3.avatarId() == 1849 && !feeds.sources[0].grant.delegated);
  auto &g = feeds.sources[0].grant;
  g.delegated = 1;
  g.interval[4] = 100;
  g.identity[4] = 90;
  memcpy(g.label, "School", 7);
  record.encode(prefs, feeds, fi);
  StoredOptions copy = record;
  assert(copy.decode(sizeof(copy), prefs, feeds, fi));
  assert(feeds.sources[0].grant.delegated &&
         !strcmp(feeds.sources[0].grant.label, "School"));
  assert(feeds.sources[0].grant.permits(90, 90) &&
         !feeds.sources[0].grant.permits(91, 90));
  assert(copy.avatarId() == 1849 && copy.avatar[0] == 57 &&
         copy.avatar[1] == 7);
  StoredOptions v2 = record;
  v2.version = 0x82;
  auto bytes = reinterpret_cast<uint8_t *>(&v2);
  v2.hash(bytes + offsetof(StoredOptions, avatar),
          offsetof(StoredOptions, avatar));
  assert(v2.decode(offsetof(StoredOptions, avatar) + 32, prefs, feeds, fi));
  assert(v2.avatarId() == 0 && fi && !v2.alerts.mask("trail"));
  assert(!copy.alerts.mask("trail") &&
         !strcmp(copy.reasons.rows[0].note, "custom"));
  copy.alerts.direct ^= 1;
  assert(!copy.decode(sizeof(copy), prefs, feeds, fi));
  assert(!record.decode(sizeof(record) - 1, prefs, feeds, fi));
  record.reasons.rows[0].kind = 98;
  record.encode(prefs, feeds, fi);
  assert(!record.decode(sizeof(record), prefs, feeds, fi));
}
