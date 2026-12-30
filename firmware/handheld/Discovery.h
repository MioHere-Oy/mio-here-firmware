#pragma once
#include "Preferences.h"
#include <stddef.h>
namespace handheld {
// The phone replaces each sender's complete selection on every Interest.
struct Selection {
  uint8_t bytes[69]{};
  unsigned size = 1;
  template <class Joined>
  void collect(const Preferences &prefs, Joined joined) {
    size = 1;
    bytes[0] = 0;
    for (const auto &tag : prefs.advertised) {
      if (!tag[0] || !memchr(tag, 0, sizeof(tag)) || !joined(tag))
        continue;
      unsigned n = strlen(tag);
      if (contains(tag))
        continue;
      bytes[size++] = n;
      memcpy(bytes + size, tag, n);
      size += n;
      ++bytes[0];
    }
  }
  bool contains(const char *tag) const {
    const unsigned need = strlen(tag);
    for (unsigned i = 1; i < size;) {
      unsigned len = bytes[i++];
      if (len == need && !memcmp(bytes + i, tag, len))
        return true;
      i += len;
    }
    return false;
  }
};

// Bound RAM by the number of recent observations, not channel membership.
// Keep empty withdrawals briefly to reject out-of-order previous snapshots.
template <unsigned N> class Observations {
  struct Entry {
    uint8_t node[8], tags[68], length;
    uint32_t sent, seen;
  };
  Entry rows[N]{};
  unsigned seconds = 0;
  bool fresh(const Entry &e, uint32_t now) const {
    return e.sent && now >= e.seen && now - e.seen < (seconds ? seconds : 120);
  }

public:
  void window(unsigned value) {
    if (value == 120 || value == 300 || value == 600)
      seconds = value;
  }
  void forget(const uint8_t *id) {
    for (auto &e : rows)
      if (e.sent && !memcmp(id, e.node, 8))
        e = Entry{};
  }
  bool observe(const uint8_t *packet, size_t size, uint32_t now,
               uint32_t sent) {
    if (!sent || size < 17 || size > 85 || memcmp(packet, "IH\1\1", 4) ||
        packet[16] > 4)
      return false;
    size_t pos = 17;
    for (unsigned i = 0; i < packet[16]; ++i) {
      if (pos >= size)
        return false;
      unsigned len = packet[pos++];
      if (!len || len > 16 || pos + len > size || memchr(packet + pos, 0, len))
        return false;
      pos += len;
    }
    if (pos != size)
      return false;
    Entry *dest = rows;
    for (auto &e : rows) {
      if (fresh(e, now) && !memcmp(e.node, packet + 4, 8)) {
        if (e.sent > sent || (e.sent == sent && !e.length && packet[16]))
          return false;
        dest = &e;
        break;
      }
      if (!fresh(e, now) || e.seen < dest->seen)
        dest = &e;
    }
    memcpy(dest->node, packet + 4, 8);
    dest->length = size - 17;
    memcpy(dest->tags, packet + 17, dest->length);
    dest->seen = now;
    dest->sent = sent;
    return true;
  }
  unsigned count(const char *tag, uint32_t now) const {
    unsigned result = 0;
    auto n = strlen(tag);
    for (const auto &e : rows) {
      if (!fresh(e, now))
        continue;
      for (unsigned i = 0; i < e.length;) {
        unsigned len = e.tags[i++];
        if (len == n && !memcmp(e.tags + i, tag, n)) {
          ++result;
          break;
        }
        i += len;
      }
    }
    return result;
  }
};
} // namespace handheld
