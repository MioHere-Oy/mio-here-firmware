#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
namespace handheld {
// LittleFS opens writes at EOF and the Arduino wrapper gives no flush/close
// result. Verify a newly opened reader before replacing a committed file.
template <class FS, class Mode, class Source>
bool writeChecked(FS &fs, const char *temp, const char *path, Mode readMode,
                  Mode writeMode, size_t size, Source source) {
  if (!size || (fs.exists(temp) && !fs.remove(temp)))
    return false;
  uint8_t expected[128], actual[128];
  bool ok = true;
  {
    auto out = fs.open(temp, writeMode);
    if (!out)
      return false;
    ok = out.size() == 0;
    for (size_t pos = 0; ok && pos < size;) {
      size_t n = source(pos, expected, sizeof(expected));
      ok = n > 0 && n <= sizeof(expected) && n <= size - pos &&
           out.write(expected, n) == n;
      pos += n;
    }
    if (ok)
      out.flush();
    out.close();
  }
  if (ok) {
    auto in = fs.open(temp, readMode);
    ok = in && in.size() == size;
    for (size_t pos = 0; ok && pos < size;) {
      size_t n = source(pos, expected, sizeof(expected));
      ok = n > 0 && n <= sizeof(expected) && n <= size - pos &&
           in.read(actual, n) == n && !memcmp(actual, expected, n);
      pos += n;
    }
    if (in)
      in.close();
  }
  if (ok && fs.rename(temp, path))
    return true;
  fs.remove(temp);
  return false;
}

// Preserve the upstream /channels2 format, including empty slot positions.
template <unsigned N, class Radio, class Channel, class Commit>
bool updateSlot(Radio &radio, int slot, const Channel &next, Commit commit) {
  Channel previous{};
  if (slot < 0 || unsigned(slot) >= N || !radio.getChannel(slot, previous) ||
      !radio.setChannel(slot, next))
    return false;
  auto source = [&](size_t offset, uint8_t *out, size_t capacity) -> size_t {
    Channel item{};
    if (offset % 68 || capacity < 68 || offset / 68 >= N ||
        !radio.getChannel(offset / 68, item))
      return 0;
    memset(out, 0, 4);
    memcpy(out + 4, item.name, 32);
    memcpy(out + 36, item.channel.secret, 32);
    return 68;
  };
  if (commit(N * 68, source))
    return true;
  radio.setChannel(slot, previous);
  return false;
}
} // namespace handheld
