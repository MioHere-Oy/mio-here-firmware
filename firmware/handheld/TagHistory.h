#pragma once
#include "Ui.h"
namespace handheld {
// Radio slots may be reassigned by the phone. Match only the original Tag.
class TagHistory {
  uint32_t serial = 0;
  bool pinned = false;
  static bool matches(const Message &m, const char *tag) {
    return !m.privateChat && *tag && !strcmp(m.tag, tag);
  }

public:
  unsigned length = 0, cursor = 0, position = 0;
  void reset() { pinned = false; }
  void select(const Message &m) {
    serial = m.serial;
    pinned = true;
  }
  template <unsigned N> static unsigned unread(Inbox<N> &box, const char *tag) {
    unsigned result = 0;
    for (unsigned i = 0; i < box.size; ++i) {
      const auto &m = box.newest(i);
      if (m.unread && matches(m, tag))
        ++result;
    }
    return result;
  }
  // Open on the oldest unread item, otherwise the newest. Only an explicit
  // navigation key may move selection while the message is retained.
  template <unsigned N>
  bool refresh(Inbox<N> &box, const char *tag, Key action = Key::None) {
    unsigned rows[N];
    cursor = position = length = 0;
    bool found = false;
    for (unsigned i = 0; i < box.size; ++i) {
      const auto &m = box.newest(i);
      if (!matches(m, tag))
        continue;
      if (pinned ? m.serial == serial : m.unread) {
        cursor = length;
        found = true;
      }
      rows[length++] = i;
    }
    if (pinned && !found)
      return false;
    if (!length)
      return true;
    move(cursor, length, action);
    position = rows[cursor];
    select(box.newest(position));
    return true;
  }
};
} // namespace handheld
