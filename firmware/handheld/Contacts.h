#pragma once
#include "Text.h"

namespace handheld {
// Full public keys identify recipients. Labels are local hints, never
// identities.
struct Contacts {
  static constexpr unsigned capacity = 16, limit = 16;
  struct Entry {
    uint8_t key[32]{};
    char label[limit + 1]{};
  };
  uint8_t count = 0;
  Entry entries[capacity]{};

  unsigned find(const uint8_t *key) const {
    for (unsigned i = 0; i < count; ++i)
      if (!memcmp(entries[i].key, key, 32))
        return i;
    return count;
  }
  const char *name(const uint8_t *key) const {
    unsigned i = find(key);
    return i < count ? entries[i].label : nullptr;
  }
  static bool validLabel(const char *s) {
    if (!*s || strlen(s) > limit)
      return false;
    bool visible = false;
    while (*s) {
      unsigned n = advance(s);
      if (uint8_t(*s) < 32 || (uint8_t(*s) >= 127 && n == 1))
        return false;
      visible |= *s != ' ';
      s += n;
    }
    return visible;
  }
  bool valid() const {
    if (count > capacity)
      return false;
    for (unsigned i = 0; i < count; i++) {
      auto &e = entries[i];
      if (!memchr(e.label, 0, sizeof(e.label)) || !validLabel(e.label) ||
          find(e.key) != i)
        return false;
    }
    return true;
  }
  bool put(const uint8_t *key, const char *s) {
    unsigned i = find(key);
    if (i == capacity || !validLabel(s))
      return false;
    if (i == count)
      ++count;
    auto &e = entries[i];
    memcpy(e.key, key, 32);
    memset(e.label, 0, sizeof(e.label));
    memcpy(e.label, s, strlen(s) + 1);
    return true;
  }
  void erase(unsigned i) {
    if (i >= count)
      return;
    --count;
    if (i < count)
      entries[i] = entries[count];
    entries[count] = Entry{};
  }
};
} // namespace handheld
