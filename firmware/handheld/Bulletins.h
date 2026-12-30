#pragma once
#include <stdint.h>
#include <string.h>

namespace handheld {
// Volatile history is owned by one signing key. Sequence numbers are compared
// only within that key, after the existing signature and grant checks.
class Bulletins {
public:
  struct Item {
    uint32_t seq = 0, received = 0;
    bool unread = false;
    char text[73]{};
  };
  static constexpr unsigned capacity = 4;

private:
  Item rows[capacity]{};
  unsigned used = 0, next = 0;

public:
  unsigned size() const { return used; }
  unsigned unread() const {
    unsigned n = 0;
    for (const auto &item : rows)
      if (item.unread)
        ++n;
    return n;
  }
  bool newer(uint32_t seq) const {
    return !used || seq > rows[(next + capacity - 1) % capacity].seq;
  }
  Item &at(unsigned index) {
    return rows[(next + capacity - 1 - index) % capacity];
  }
  bool append(uint32_t seq, uint32_t now, const uint8_t *text, unsigned bytes) {
    if (!newer(seq) || !bytes || bytes > 72 || memchr(text, 0, bytes))
      return false;
    auto &item = rows[next];
    item = Item{};
    item.seq = seq;
    item.received = now;
    item.unread = true;
    memcpy(item.text, text, bytes);
    next = (next + 1) % capacity;
    if (used < capacity)
      ++used;
    return true;
  }
};
struct BulletinCursor {
  bool pinned = false;
  uint32_t sequence = 0;
  unsigned position = 0;
  void select(Bulletins &history, unsigned i) {
    position = i;
    sequence = history.at(i).seq;
    pinned = true;
  }
  bool refresh(Bulletins &history) {
    if (!pinned) {
      if (!history.size())
        return true;
      unsigned i = history.size();
      while (i && !history.at(i - 1).unread)
        --i;
      select(history, i ? i - 1 : 0);
      return true;
    }
    for (unsigned i = 0; i < history.size(); ++i)
      if (history.at(i).seq == sequence) {
        position = i;
        return true;
      }
    return false;
  }
};
} // namespace handheld
