#pragma once
#include "ihere/security/sha256_hmac.hpp"
#include <math.h>
#include <stdint.h>
#include <string.h>
namespace handheld {
// Two buffers keep the previous sheet readable until a complete transfer
// passes integrity checks. No received map is written to persistent storage.
class MapSheet {
public:
  static constexpr unsigned bitmap = 6, places = bitmap + 8192, stride = 24,
                            limit = 32;
  static constexpr unsigned capacity = places + limit * stride + 16;

private:
  uint8_t buffers[2][capacity]{};
  unsigned current = 0, used = 0;
  uint32_t session = 0, last = 0;
  bool ready = false;
  static unsigned word(const uint8_t *p) { return p[0] + 256u * p[1]; }
  const uint8_t *data() const { return buffers[current]; }
  static bool valid(const uint8_t *p, unsigned n) {
    const unsigned maxTile = p[0] == 2 ? 16382 : 4094;
    if (n < places + 16 || (p[0] != 1 && p[0] != 2) || word(p + 1) > maxTile ||
        word(p + 3) > maxTile || p[5] > limit ||
        n != places + stride * p[5] + 16)
      return false;
    for (unsigned i = 0; i < p[5]; ++i) {
      const auto *name = p + places + i * stride + 2;
      if (!*name || name[21])
        return false;
      for (unsigned j = 0; j < 21 && name[j]; ++j)
        if (name[j] < 32 || name[j] == 127)
          return false;
    }
    uint8_t digest[32];
    ihere::security::Sha256::digest(p, n - 16, digest);
    return !memcmp(digest, p + n - 16, 16);
  }

public:
  bool loaded() const { return ready; }
  unsigned count() const { return ready ? data()[5] : 0; }
  const uint8_t *place(unsigned i) const {
    return i < count() ? data() + places + i * stride : nullptr;
  }
  bool pixel(int x, int y) const {
    return ready && unsigned(x) < 256 && unsigned(y) < 256 &&
           (data()[bitmap + y * 32 + x / 8] & (1u << (x % 8)));
  }
  bool project(double lat, double lon, int &x, int &y) const {
    if (!ready || !(lat >= -85.05112878 && lat <= 85.05112878) ||
        !(lon >= -180 && lon <= 180))
      return false;
    constexpr double pi = 3.141592653589793;
    const double world = data()[0] == 2 ? 16384 : 4096;
    x = int(floor(((lon + 180) / 360 * world - word(data() + 1)) * 128));
    y = int(floor(((1 - asinh(tan(lat * pi / 180)) / pi) * (world / 2) -
                   word(data() + 3)) *
                  128));
    return unsigned(x) < 256 && unsigned(y) < 256;
  }
  void clear() {
    memset(buffers, 0, sizeof(buffers));
    ready = false;
    used = 0;
  }
  void expire(uint32_t now, uint32_t epoch, bool connected) {
    if (used &&
        (!connected || epoch != session || uint32_t(now - last) >= 15000)) {
      memset(buffers[1 - current], 0, used);
      used = 0;
    }
  }
  // LE offset, last flag, 1..160 bytes. Responses echo next offset.
  int write(const uint8_t *p, size_t n, uint32_t now, uint32_t epoch) {
    expire(now, epoch, true);
    if (n < 4 || n > 163 || p[2] > 1)
      return -1;
    unsigned offset = word(p);
    if (!offset) {
      used = 0;
      session = epoch;
    }
    if (offset != used || n - 3 > capacity - used)
      return -1;
    auto *next = buffers[1 - current];
    memcpy(next + used, p + 3, n - 3);
    used += n - 3;
    last = now;
    if (!p[2])
      return used;
    unsigned total = used;
    used = 0;
    if (!valid(next, total)) {
      memset(next, 0, total);
      return -1;
    }
    current = 1 - current;
    ready = true;
    memset(buffers[1 - current], 0, capacity);
    return total;
  }
};
} // namespace handheld
