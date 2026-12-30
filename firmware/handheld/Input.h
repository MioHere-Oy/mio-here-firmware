#pragma once
#include "Text.h"
#include <stdint.h>
#include <string.h>

namespace handheld {
enum class Key : uint8_t {
  None,
  Up,
  Down,
  Left,
  Right,
  Ok,
  Back,
  Del,
  D0,
  D1,
  D2,
  D3,
  D4,
  D5,
  D6,
  D7,
  D8,
  D9,
  Star,
  Hash,
  HoldDel
};

// TCA8418 FIFO numbers are one-based, with a fixed stride of ten.
// Physical row 3 is unpopulated on the T9 keypad.
inline Key matrixKey(uint8_t event) {
  if (!(event & 0x80))
    return Key::None;
  const unsigned index = (event & 0x7f) - 1u;
  if (index % 10 > 2)
    return Key::None;
  if (index / 10 < 3)
    return Key(unsigned(Key::D1) + index / 10 * 3 + index % 10);
  if (index / 10 != 4)
    return Key::None;
  constexpr Key last[] = {Key::Star, Key::D0, Key::Hash};
  return last[index % 10];
}

struct Debounce {
  bool stable = false, sample = false;
  uint32_t changed = 0;
  bool pressed(bool down, uint32_t now) {
    if (down != sample) {
      sample = down;
      changed = now;
    }
    if (stable == sample || uint32_t(now - changed) < 25)
      return false;
    stable = down;
    return stable;
  }
};

class Editor {
public:
  static constexpr unsigned channelBytes = 120, directBytes = 160;

private:
  char value_[directBytes + 1]{};
  unsigned length_ = 0, cursor_ = 0, cycle_ = 0;
  uint32_t last_ = 0;
  Key pending_ = Key::None;
  unsigned mode_ = 0;

public:
  const char *text() const { return value_; }
  unsigned length() const { return length_; }
  unsigned cursor() const { return cursor_; }
  const char *mode() const {
    return mode_ == 0 ? "abc" : mode_ == 1 ? "ABC" : "123";
  }
  void clear() { *this = Editor{}; }
  bool load(const char *s) {
    if (strlen(s) >= sizeof(value_))
      return false;
    clear();
    memcpy(value_, s, strlen(s) + 1);
    length_ = cursor_ = strlen(s);
    return true;
  }
  bool insertEmoji(unsigned id, unsigned limit = channelBytes);
  bool edit(Key key, uint32_t now, unsigned limit = channelBytes,
            bool finnish = false);
};
} // namespace handheld
