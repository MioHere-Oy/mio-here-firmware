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
  Hash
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
  char value_[121]{};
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
  bool edit(Key key, uint32_t now, unsigned limit = 120, bool finnish = false) {
    static const char *const letters[] = {" 0",   ".,?!1", "abc2",  "def3",
                                          "ghi4", "jkl5",  "mno6",  "pqrs7",
                                          "tuv8", "wxyz9", "-_@:/+"};
    if (key == Key::Hash) {
      pending_ = Key::None;
      mode_ = (mode_ + 1) % 3;
      return true;
    }
    if (key == Key::Left || key == Key::Right || key == Key::Del) {
      pending_ = Key::None;
      unsigned start = cursor_;
      if (cursor_) {
        --start;
        while (start && (value_[start] & 0xc0) == 0x80)
          --start;
      }
      if (key == Key::Left)
        cursor_ = start;
      if (key == Key::Right && cursor_ < length_)
        cursor_ += advance(value_ + cursor_);
      if (key == Key::Del && cursor_) {
        memmove(value_ + start, value_ + cursor_, length_ - cursor_ + 1);
        length_ -= cursor_ - start;
        cursor_ = start;
      }
      return true;
    }
    if (key < Key::D0 || key > Key::Star)
      return false;
    unsigned digit = unsigned(key) - unsigned(Key::D0);
    const char *options = letters[digit];
    const bool numeric = mode_ == 2 && digit < 10;
    if (finnish && digit == 2)
      options = mode_ == 1 ? "ABCÄÅ2" : "abcäå2";
    if (finnish && digit == 6)
      options = mode_ == 1 ? "MNOÖ6" : "mnoö6";
    bool replace = !numeric && key == pending_ && uint32_t(now - last_) < 750;
    unsigned nextCycle = replace ? (cycle_ + 1) % glyphs(options) : 0;
    for (unsigned i = 0; i < nextCycle; ++i)
      options += advance(options);
    unsigned bytes = numeric ? 1 : advance(options);
    unsigned start = cursor_;
    if (replace) {
      --start;
      while (start && (value_[start] & 0xc0) == 0x80)
        --start;
    }
    unsigned result = length_ - (cursor_ - start) + bytes;
    if (result > limit || result >= sizeof(value_))
      return false;
    memmove(value_ + start + bytes, value_ + cursor_, length_ - cursor_ + 1);
    if (numeric)
      value_[start] = char('0' + digit);
    else
      memcpy(value_ + start, options, bytes);
    if (mode_ == 1 && value_[start] >= 'a' && value_[start] <= 'z')
      value_[start] -= 'a' - 'A';
    cursor_ = start + bytes;
    length_ = result;
    cycle_ = nextCycle;
    last_ = now;
    pending_ = key;
    return true;
  }
};
} // namespace handheld
