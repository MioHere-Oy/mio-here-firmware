#pragma once
#include "Alerts.h"
#include "Contacts.h"
#include "Feeds.h"
#include "MioHereEmojiCatalog.h"
#include "Preferences.h"
#include "Timing.h"
#include "ihere/security/sha256_hmac.hpp"
#include <stddef.h>

namespace handheld {
// No message bodies or private credentials are included in this file.
struct StoredOptions {
  // Low seven bits are the format version. Existing v1 records use English.
  uint8_t version = 1;
  Preferences preferences{};
  uint8_t count = 0;
  uint8_t keys[8][32]{};
  Alerts alerts{};
  Reasons reasons{};
  uint8_t avatar[2]{};
  unsigned avatarId() const { return avatar[0] + 256u * avatar[1]; }
  void setAvatar(unsigned id) {
    avatar[0] = uint8_t(id);
    avatar[1] = uint8_t(id >> 8);
  }
  Grant grants[8]{};
  Contacts contacts{};
  Timing timing{};
  uint8_t checksum[32]{};
  void hash(uint8_t *out,
            size_t bytes = offsetof(StoredOptions, checksum)) const {
    ihere::security::Sha256::digest(reinterpret_cast<const uint8_t *>(this),
                                    bytes, out);
  }
  void encode(const Preferences &options, const Feeds &feeds, bool finnish) {
    version = finnish ? 0x86 : 6;
    preferences = options;
    count = feeds.count;
    memset(keys, 0, sizeof(keys));
    for (unsigned i = 0; i < count; ++i)
      memcpy(keys[i], feeds.sources[i].key, 32);
    for (unsigned i = 0; i < 8; ++i)
      grants[i] = i < count ? feeds.sources[i].grant : Grant{};
    hash(checksum);
  }
  bool decode(size_t size, Preferences &options, Feeds &feeds, bool &finnish) {
    const bool legacy = size == offsetof(StoredOptions, alerts) + 32;
    const bool v2 = size == offsetof(StoredOptions, avatar) + 32;
    const bool v3 = size == offsetof(StoredOptions, grants) + 32;
    const bool v4 = size == offsetof(StoredOptions, contacts) + 32;
    const bool v5 = size == offsetof(StoredOptions, timing) + 32;
    if (!legacy && !v2 && !v3 && !v4 && !v5 && size != sizeof(*this))
      return false;
    size_t payload = size - 32;
    const auto *stored = reinterpret_cast<const uint8_t *>(this) + payload;
    uint8_t check[32];
    hash(check, payload);
    if ((version & 0x7f) != (legacy ? 1
                             : v2   ? 2
                             : v3   ? 3
                             : v4   ? 4
                             : v5   ? 5
                                    : 6) ||
        count > 8 || preferences.blockedCount > 32 || memcmp(stored, check, 32))
      return false;
    if (legacy || v2 || v3 || v4 || v5)
      timing = Timing{};
    if (!timing.valid())
      return false;
    if (legacy || v2 || v3 || v4)
      contacts = Contacts{};
    if (!contacts.valid())
      return false;
    if (legacy) {
      static const Alerts defaults{};
      static const Reasons blank{};
      alerts = defaults;
      reasons = blank;
    }
    if (legacy || v2 || v3)
      for (auto &g : grants)
        g = Grant{};
    for (unsigned i = 0; i < count; ++i)
      if (!grants[i].valid())
        return false;
    if (legacy || v2)
      setAvatar(0);
    if (avatarId() >= MIOHERE_NODE_AVATAR_COUNT)
      return false;
    if (!alerts.valid() || !reasons.valid())
      return false;
    for (auto &tag : preferences.advertised)
      if (!memchr(tag, 0, sizeof(tag)))
        return false;
    finnish = (version & 0x80) != 0;
    options = preferences;
    feeds.count = count;
    for (unsigned i = 0; i < count; ++i)
      feeds.sources[i].grant = grants[i];
    for (unsigned i = 0; i < count; ++i)
      memcpy(feeds.sources[i].key, keys[i], 32);
    return true;
  }
};
} // namespace handheld
