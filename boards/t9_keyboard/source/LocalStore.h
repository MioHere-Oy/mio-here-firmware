#pragma once
#include "CheckedFile.h"
#include "StoredOptions.h"
#include <InternalFileSystem.h>
namespace handheld {
struct LocalRecord : StoredOptions {
  bool save(const Preferences &options, const Feeds &feeds, bool finnish) {
    encode(options, feeds, finnish);
    using namespace Adafruit_LittleFS_Namespace;
    return writeChecked(
        InternalFS, "/t9.tmp", "/t9.ui", FILE_O_READ, FILE_O_WRITE,
        sizeof(*this), [this](size_t pos, uint8_t *out, size_t capacity) {
          size_t n = sizeof(*this) - pos;
          if (n > capacity)
            n = capacity;
          memcpy(out, reinterpret_cast<const uint8_t *>(this) + pos, n);
          return n;
        });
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
