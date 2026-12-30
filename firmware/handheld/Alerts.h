#pragma once
#include <stdint.h>
#include <string.h>

namespace handheld {
// Persist by Tag name so a reused slot never inherits another Tag's policy.
struct Alerts {
  enum Event : uint8_t { Message = 1, NewNode = 2 };
  struct Rule {
    char tag[17]{};
    uint8_t mask = 0;
  };
  Rule rules[40]{};
  uint8_t direct = 1, bulletin = 1;
  uint8_t mask(const char *tag) const {
    for (const auto &r : rules)
      if (*r.tag && !strcmp(r.tag, tag))
        return r.mask;
    return Message;
  }
  bool set(const char *tag, uint8_t value) {
    if (!tag || !*tag || strlen(tag) > 16 || value > 3)
      return false;
    Rule *target = nullptr;
    for (auto &r : rules) {
      if (!strcmp(r.tag, tag)) {
        target = &r;
        break;
      }
      if (!target && !*r.tag)
        target = &r;
    }
    if (!target)
      return value == Message;
    *target = Rule{};
    if (value != Message) {
      memcpy(target->tag, tag, strlen(tag) + 1);
      target->mask = value;
    }
    return true;
  }
  bool valid() const {
    if (direct > 1 || bulletin > 1)
      return false;
    for (auto &r : rules)
      if (!memchr(r.tag, 0, sizeof(r.tag)) || r.mask > 3)
        return false;
    return true;
  }
};
struct Reasons {
  enum Kind : uint8_t { Unspecified, Spam, Abuse, Noise, Other };
  struct Detail {
    uint8_t kind = Unspecified;
    char note[49]{};
  };
  Detail rows[32]{};
  bool valid() const {
    for (auto &r : rows)
      if (r.kind > Other || !memchr(r.note, 0, sizeof(r.note)))
        return false;
    return true;
  }
  void erase(unsigned index, unsigned count) {
    if (!count || count > 32 || index >= count)
      return;
    rows[index] = rows[count - 1];
    rows[count - 1] = Detail{};
  }
};
// A peer can introduce itself on up to four matching interests per frame.
// Remember actual names to prevent a reused channel slot inheriting a visit.
struct Visits {
  char tags[4][17]{};
  uint8_t next = 0;
  bool contains(const char *tag) const {
    if (!tag || !*tag)
      return false;
    for (const auto &name : tags)
      if (!strcmp(name, tag))
        return true;
    return false;
  }
  bool observe(const uint8_t *bytes, size_t size, const Alerts &alerts) {
    if (!size || !bytes[0] || bytes[0] > 4)
      return false;
    size_t offset = 1;
    Visits staged = *this;
    bool notify = false;
    for (unsigned i = 0; i < bytes[0]; ++i) {
      if (offset >= size)
        return false;
      size_t n = bytes[offset++];
      if (!n || n > 16 || offset + n > size || memchr(bytes + offset, 0, n))
        return false;
      char tag[17]{};
      memcpy(tag, bytes + offset, n);
      offset += n;
      if (staged.contains(tag))
        continue;
      memcpy(staged.tags[staged.next], tag, sizeof(tag));
      staged.next = (staged.next + 1) % 4;
      notify |= (alerts.mask(tag) & Alerts::NewNode) != 0;
    }
    if (offset != size)
      return false;
    *this = staged;
    return notify;
  }
};
class Chime {
  uint32_t last = 0;
  bool played = false;

public:
  bool allowed(bool enabled, uint32_t now) {
    if (!enabled || (played && uint32_t(now - last) < 3000))
      return false;
    last = now;
    played = true;
    return true;
  }
};
} // namespace handheld
