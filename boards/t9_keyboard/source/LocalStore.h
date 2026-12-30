#pragma once
#include "StoredOptions.h"
#include <InternalFileSystem.h>
namespace handheld {
struct LocalRecord : StoredOptions {
  bool save(const Preferences &options, const Feeds &feeds, bool finnish) {
    encode(options, feeds, finnish);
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
    const size_t length = file.size();
    bool ok =
        length <= sizeof(*this) && file.read((uint8_t *)this, length) == length;
    file.close();
    if (ok && decode(length, options, feeds, finnish))
      return true;
    static const StoredOptions blank{};
    static_cast<StoredOptions &>(*this) = blank;
    return false;
  }
};
static_assert(sizeof(LocalRecord) == sizeof(StoredOptions),
              "Unexpected storage padding");
} // namespace handheld
