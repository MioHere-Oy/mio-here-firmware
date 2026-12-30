#pragma once
#include "Input.h"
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
  char rows[6][22]{};
  int focus = -1;
  void line(unsigned y, const char *fmt, ...) {
    if (y >= 6)
      return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(rows[y], sizeof(rows[y]), fmt, ap);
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
    line(5, "OK Open    Back Exit");
  }
  void compose(const Editor &e, const char *title, unsigned limit) {
    line(0, "%s", title);
    unsigned first = e.cursor() > 59 ? e.cursor() - 59 : 0;
    for (unsigned i = first; i <= e.length() && i < first + 60; ++i) {
      unsigned j = i - first;
      rows[1 + j / 20][j % 20] =
          i == e.cursor() ? '_' : e.text()[i - (i > e.cursor())];
    }
    line(4, "%s  %u/%u   # Mode", e.mode(), e.length(), limit);
    line(5, "OK Confirm  DEL Erase");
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
struct Message {
  uint8_t node[8]{};
  char tag[17]{};
  char body[161]{};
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
  unsigned next = 0;

public:
  unsigned size = 0;
  Message &push() {
    auto &entry = entries[next];
    entry = Message{};
    next = (next + 1) % N;
    if (size < N)
      ++size;
    return entry;
  }
  Message &newest(unsigned index) {
    return entries[(next + N - 1 - index) % N];
  }
  void acknowledge(uint32_t code) {
    if (!code)
      return;
    for (unsigned i = 0; i < size; ++i) {
      auto &m = newest(i);
      if (m.state == Message::Pending && m.ack == code)
        m.state = Message::Delivered;
    }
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
