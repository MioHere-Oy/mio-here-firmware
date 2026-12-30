#pragma once
#include "Input.h"
#include "Text.h"
#include <stdarg.h>
#include <stdio.h>

namespace handheld {
class ScreenTimer {
  uint32_t lastInput = 0;
  bool sleeping = false;

public:
  enum Action { Idle, Sleep, Wake, Dispatch };
  bool asleep() const { return sleeping; }
  Action update(uint32_t now, Key key) {
    if (key != Key::None) {
      lastInput = now;
      if (!sleeping)
        return Dispatch;
      sleeping = false;
      return Wake; // never send a draft or confirm deletion on the wake press
    }
    if (!sleeping && uint32_t(now - lastInput) >= 60000) {
      sleeping = true;
      return Sleep;
    }
    return Idle;
  }
};
struct View {
  char rows[6][rowBytes]{};
  bool finnish = false;
  int focus = -1;
  void line(unsigned y, const char *fmt, ...) {
    if (y >= 6)
      return;
    va_list ap;
    va_start(ap, fmt);
    char buffer[96];
    vsnprintf(buffer, sizeof(buffer), fmt, ap);
    slice(rows[y], buffer, 0, 21);
    va_end(ap);
  }
  void menu(const char *title, const char *const *entries, unsigned count,
            unsigned selected) {
    line(0, "%s", title);
    unsigned first = selected > 3 ? selected - 3 : 0;
    for (unsigned i = first; i < count && i < first + 4; ++i)
      line(1 + i - first, "%s", entries[i]);
    if (selected < count)
      focus = 1 + selected - first;
    line(5, "%s", translate(finnish, "OK Open    Back Exit"));
  }
  void compose(const Editor &e, const char *title, unsigned limit) {
    line(0, "%s", title);
    char marked[Editor::directBytes + 2];
    memcpy(marked, e.text(), e.cursor());
    marked[e.cursor()] = '_';
    memcpy(marked + e.cursor() + 1, e.text() + e.cursor(),
           e.length() - e.cursor() + 1);
    unsigned caret = glyphs(marked) - glyphs(e.text() + e.cursor()) - 1;
    unsigned first = caret > 59 ? caret - 59 : 0;
    for (unsigned i = 0; i < 3; ++i)
      slice(rows[1 + i], marked, first + i * 20, 20);
    line(4, "%s  %u/%u   # %s", e.mode(), e.length(), limit,
         translate(finnish, "Mode"));
    line(5, "%s", translate(finnish, "OK Confirm  DEL Erase"));
  }
};
inline void move(unsigned &selected, unsigned count, Key key) {
  if (!count) {
    selected = 0;
    return;
  }
  if (key == Key::Down)
    selected = (selected + 1) % count;
  if (key == Key::Up)
    selected = (selected + count - 1) % count;
}
// Packet IDs come from authenticated frames. Keep a bounded recent set across
// channel changes, independent of phone delivery and message history.
class RecentPackets {
  uint8_t ids[64][16]{};
  unsigned used = 0, next = 0;

public:
  bool remember(const uint8_t *id) {
    for (unsigned i = 0; i < used; ++i)
      if (!memcmp(ids[i], id, 16))
        return false;
    memcpy(ids[next], id, 16);
    next = (next + 1) % 64;
    if (used < 64)
      ++used;
    return true;
  }
};
struct Message {
  uint8_t hops = 0;
  bool privateChat = false;
  uint8_t peer[32]{};
  uint32_t serial = 0;
  void bindPeer(const uint8_t *key, const char *origin) {
    privateChat = true;
    memcpy(peer, key, 32);
    if (origin)
      snprintf(tag, sizeof(tag), "%s", origin);
  }
  bool unread = false, hidden = false;
  uint32_t timestamp = 0;
  uint8_t node[8]{};
  char tag[17]{};
  char body[Editor::directBytes + 1]{};
  uint32_t ack = 0, deadline = 0;
  enum State : uint8_t {
    Received,
    Queued,
    Pending,
    Delivered,
    Unconfirmed
  } state = Received;
};
template <unsigned N> class Inbox {
  Message entries[N]{};
  uint32_t sequence = 0;
  unsigned next = 0, retained = 0;
  static_assert(N > 0 && N <= 255, "Inbox indices must fit in a byte");
  uint8_t visible[N]{};
  void reindex() {
    size = 0;
    for (unsigned i = 0; i < retained; ++i) {
      unsigned slot = (next + N - 1 - i) % N;
      if (!entries[slot].hidden)
        visible[size++] = slot;
    }
  }

public:
  unsigned size = 0;
  void hideReceived(const uint8_t *node, bool hidden) {
    for (auto &m : entries) {
      if (m.state == Message::Received && !memcmp(m.node, node, 8)) {
        m.hidden = hidden;
        if (hidden)
          m.unread = false;
      }
    }
    reindex();
  }
  Message &push() {
    auto &entry = entries[next];
    entry = Message{};
    entry.hops = 255; // Keep unused messages zero-initialized in BSS.
    entry.serial = ++sequence;
    next = (next + 1) % N;
    if (retained < N)
      ++retained;
    reindex();
    return entry;
  }
  Message &incoming(uint32_t stamp, bool browsing, unsigned &position,
                    unsigned &offset) {
    const bool keep = browsing && size;
    auto &m = push();
    if (keep) {
      if (position + 1 < size)
        ++position;
      else {
        position = size - 1;
        offset = 0;
      }
    }
    m.unread = true;
    m.timestamp = stamp;
    return m;
  }
  unsigned unread() const {
    unsigned count = 0;
    for (const auto &m : entries)
      if (m.unread)
        ++count;
    return count;
  }
  Message &newest(unsigned index) { return entries[visible[index]]; }
  void bindDirect(Message &target, const uint8_t *key, const char *heardTag) {
    // Preserve the original local discovery context while a thread survives.
    for (unsigned i = 1; i < size; ++i) {
      const auto &prior = newest(i);
      if (prior.privateChat && prior.tag[0] && !memcmp(prior.peer, key, 32)) {
        heardTag = prior.tag;
        break;
      }
    }
    target.bindPeer(key, heardTag);
  }
  const uint8_t *acknowledge(uint32_t code) {
    if (!code)
      return nullptr;
    Message *match = nullptr;
    for (unsigned i = 0; i < size; ++i) {
      auto &m = newest(i);
      if (m.state != Message::Pending || m.ack != code)
        continue;
      if (match)
        return nullptr;
      match = &m;
    }
    if (!match)
      return nullptr;
    match->state = Message::Delivered;
    return match->privateChat ? match->peer : nullptr;
  }
  void expire(uint32_t now) {
    for (unsigned i = 0; i < size; ++i) {
      auto &m = newest(i);
      if (m.state == Message::Pending && int32_t(now - m.deadline) >= 0)
        m.state = Message::Unconfirmed;
    }
  }
};
} // namespace handheld
