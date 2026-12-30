#pragma once
#include "Ui.h"
namespace handheld {
// Indices are temporary. Keep only the peer key and message serial across
// redraws so a new packet cannot silently change the selected recipient.
template <unsigned N> class Threads {
  uint8_t key[32]{};
  bool selected = false;
  uint32_t serial = 0;
  unsigned heads[N]{}, rows[N]{};

public:
  unsigned count = 0, choice = 0, length = 0, cursor = 0, unread = 0;
  void reset() {
    selected = false;
    serial = 0;
  }
  void select(const Message &m) {
    selected = true;
    memcpy(key, m.peer, 32);
    serial = m.serial;
  }
  bool refresh(Inbox<N> &box, Key action = Key::None, bool reading = false) {
    count = length = cursor = choice = unread = 0;
    bool found = false;
    for (unsigned i = 0; i < box.size; ++i) {
      auto &m = box.newest(i);
      if (!m.privateChat)
        continue;
      unsigned j = 0;
      while (j < count && memcmp(box.newest(heads[j]).peer, m.peer, 32))
        ++j;
      if (j == count)
        heads[count++] = i;
      if (selected && !memcmp(key, m.peer, 32)) {
        choice = j;
        found = true;
      }
    }
    if (!count || (selected && !found))
      return false;
    if (!reading)
      move(choice, count, action);
    auto &head = box.newest(heads[choice]);
    if (!reading || !selected)
      select(head);
    bool present = false;
    for (unsigned i = 0; i < box.size; ++i) {
      auto &m = box.newest(i);
      if (!m.privateChat || memcmp(m.peer, key, 32))
        continue;
      if (m.serial == serial) {
        cursor = length;
        present = true;
      }
      rows[length++] = i;
      if (m.unread)
        ++unread;
    }
    if (reading && !present)
      return false;
    if (reading)
      move(cursor, length, action);
    serial = box.newest(rows[cursor]).serial;
    return true;
  }
  unsigned position() const { return rows[cursor]; }
};
} // namespace handheld
