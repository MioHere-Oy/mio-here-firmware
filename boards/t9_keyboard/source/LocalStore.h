#pragma once
#include "Feeds.h"
#include "Preferences.h"
#include <InternalFileSystem.h>
#include <SHA256.h>

namespace handheld {
// No message bodies or private credentials are included in this file.
struct LocalRecord {
  // Low seven bits are the format version. Existing v1 records use English.
  uint8_t version = 1;
  Preferences preferences{};
  uint8_t count = 0;
  uint8_t keys[8][32]{};
  uint8_t checksum[32]{};
  void hash(uint8_t *out) const {
    SHA256 sha;
    sha.reset();
    sha.update(this, offsetof(LocalRecord, checksum));
    sha.finalize(out, 32);
  }
  bool save(const Preferences &options, const Feeds &feeds, bool finnish) {
    version = finnish ? 0x81 : 1;
    preferences = options;
    count = feeds.count;
    memset(keys, 0, sizeof(keys));
    for (unsigned i = 0; i < count; ++i)
      memcpy(keys[i], feeds.sources[i].key, 32);
    hash(checksum);
    InternalFS.remove("/t9.tmp");
    auto file =
        InternalFS.open("/t9.tmp", Adafruit_LittleFS_Namespace::FILE_O_WRITE);
    if (!file)
      return false;
    bool ok = file.write((const uint8_t *)this, sizeof(*this)) == sizeof(*this);
    file.flush();
    file.close();
    return ok && InternalFS.rename("/t9.tmp", "/t9.ui");
  }
  bool load(Preferences &options, Feeds &feeds, bool &finnish) {
    if (!InternalFS.exists("/t9.ui"))
      return true;
    auto file =
        InternalFS.open("/t9.ui", Adafruit_LittleFS_Namespace::FILE_O_READ);
    if (!file)
      return false;
    bool ok = file.size() == sizeof(*this) &&
              file.read((uint8_t *)this, sizeof(*this)) == sizeof(*this);
    file.close();
    uint8_t check[32];
    hash(check);
    if (!ok || (version & 0x7f) != 1 || count > 8 ||
        preferences.blockedCount > 32 || memcmp(check, checksum, 32))
      return false;
    for (auto &tag : preferences.advertised)
      if (!memchr(tag, 0, sizeof(tag)))
        return false;
    finnish = (version & 0x80) != 0;
    options = preferences;
    feeds.count = count;
    for (unsigned i = 0; i < count; ++i)
      memcpy(feeds.sources[i].key, keys[i], 32);
    return true;
  }
};
} // namespace handheld
