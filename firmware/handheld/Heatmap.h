#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace handheld {
struct Area {
  uint8_t scale;
  uint16_t row, column;
  unsigned km() const {
    constexpr unsigned widths[] = {1, 5, 10, 20};
    return scale < 4 ? widths[scale] : 0;
  }
  unsigned rows() const { return km() ? unsigned(180.0 * 110.574 / km()) : 0; }
  unsigned columns() const {
    if (!rows() || row >= rows())
      return 0;
    double step = 180.0 / rows();
    double edge = fmax(fabs(-90 + row * step), fabs(-90 + (row + 1) * step));
    unsigned count = unsigned(2 * 3.141592653589793 * 6356.7523 *
                              cos(edge * 3.141592653589793 / 180) / km());
    return count ? count : 1;
  }
  bool valid() const { return column < columns(); }
  double latitude() const { return -90 + (row + 0.5) * 180 / rows(); }
  double longitude() const { return -180 + (column + 0.5) * 360 / columns(); }
};
class Heatmap {
  struct Item {
    uint8_t id[8];
    uint32_t seq, received, sent;
    Area area;
    char names[4][17];
    bool used, active;
    bool matches(const char *tag) const {
      for (auto &n : names)
        if (n[0] && !strcmp(n, tag))
          return true;
      return false;
    }
  };
  Item entries[64]{};
  static uint16_t le16(const uint8_t *p) {
    return p[0] | (uint16_t(p[1]) << 8);
  }
  static bool fresh(const Item &e, uint32_t now) {
    return e.used && now >= e.received && now - e.received < 900;
  }

public:
  bool observe(const uint8_t *data, size_t size, uint32_t now,
               uint32_t sentAt = 0) {
    if (size < 17 || memcmp(data, "IH\1\5", 4) || data[16] > 1)
      return false;
    Item next{};
    next.active = data[16];
    next.received = now;
    next.sent = sentAt;
    next.used = true;
    memcpy(next.id, data + 4, 8);
    memcpy(&next.seq, data + 12, 4);
    if (!next.active) {
      if (size != 17)
        return false;
    } else {
      if (size < 25 || !data[22] || data[22] > 4)
        return false;
      next.area = {data[17], le16(data + 18), le16(data + 20)};
      if (!next.area.valid())
        return false;
      size_t pos = 23;
      for (unsigned i = 0; i < data[22]; ++i) {
        if (pos >= size)
          return false;
        unsigned n = data[pos++];
        if (!n || n > 16 || pos + n > size || memchr(data + pos, 0, n))
          return false;
        memcpy(next.names[i], data + pos, n);
        pos += n;
      }
      if (pos != size)
        return false;
    }
    Item *dest = &entries[0];
    for (auto &e : entries) {
      if (fresh(e, now) && !memcmp(e.id, next.id, 8)) {
        // A phone and a standalone keyboard have independent sequence counters.
        // Prefer authenticated send time. A same-second withdrawal wins.
        if (e.sent > next.sent ||
            (e.sent == next.sent &&
             (e.active != next.active && next.sent ? next.active
                                                   : e.seq >= next.seq)))
          return false;
        dest = &e;
        break;
      }
      if (!fresh(e, now) || e.received < dest->received)
        dest = &e;
    }
    *dest = next;
    return true;
  }
  template <class Visit>
  void areas(const char *tag, uint32_t now, Visit visit) const {
    for (const auto &e : entries)
      if (fresh(e, now) && e.active && e.matches(tag))
        visit(e.area);
  }
  void forget(const uint8_t *id) {
    for (auto &e : entries)
      if (e.used && !memcmp(e.id, id, 8))
        e = Item{};
  }
  // Centre on the most recently heard area. Project cell centres only,
  // never individual GPS positions or node markers.
  unsigned project(const char *tag, uint32_t now, unsigned spanKm,
                   uint8_t (&grid)[4][20]) const {
    memset(grid, 0, sizeof(grid));
    const Item *centre = nullptr;
    for (auto &e : entries)
      if (fresh(e, now) && e.active && e.matches(tag) &&
          (!centre || e.received > centre->received))
        centre = &e;
    if (!centre || !spanKm)
      return 0;
    unsigned total = 0;
    for (auto &e : entries) {
      if (!fresh(e, now) || !e.active || !e.matches(tag))
        continue;
      double lon = e.area.longitude() - centre->area.longitude();
      if (lon > 180)
        lon -= 360;
      if (lon < -180)
        lon += 360;
      double dx =
          lon * 111.0 * cos(centre->area.latitude() * 3.141592653589793 / 180);
      double dy = (e.area.latitude() - centre->area.latitude()) * 110.574;
      int x = 10 + int(round(dx / spanKm)), y = 2 - int(round(dy / spanKm));
      if (x < 0 || x >= 20 || y < 0 || y >= 4)
        continue;
      ++grid[y][x];
      ++total;
    }
    return total;
  }
};
} // namespace handheld
