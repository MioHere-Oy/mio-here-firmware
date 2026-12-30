#pragma once
#include "Input.h"
namespace handheld {
// DEL is dispatched on release. A long hold never deletes a character or
// opens the confirmation for a destructive action.
class DeleteGesture {
  uint32_t start = 0;
  bool pending = false;

public:
  void reset() { pending = false; }
  Key update(uint32_t now, bool pressed, bool held, Key other) {
    if (other != Key::None) {
      const bool overlap = pending || pressed || held;
      reset();
      return overlap ? Key::None : other;
    }
    if (pressed) {
      start = now;
      pending = true;
    }
    if (!pending)
      return Key::None;
    if (uint32_t(now - start) >= 800) {
      reset();
      return Key::HoldDel;
    }
    if (held)
      return Key::None;
    reset();
    return Key::Del;
  }
};

class KeyCheck {
  uint32_t seen = 0;
  Key last = Key::None;

public:
  static constexpr unsigned total = unsigned(Key::Hash);
  static_assert(total == 19, "Update front-panel key layout");
  void record(Key k) {
    if (k == Key::None || unsigned(k) > total)
      return;
    seen |= 1u << (unsigned(k) - 1);
    last = k;
  }
  bool tested(Key k) const {
    return k != Key::None && unsigned(k) <= total &&
           (seen & (1u << (unsigned(k) - 1)));
  }
  unsigned count() const { return __builtin_popcount(seen); }
  const char *name() const {
    static constexpr const char *names[] = {
        "-", "UP", "DOWN", "LEFT", "RIGHT", "OK", "BACK", "DEL", "0", "1",
        "2", "3",  "4",    "5",    "6",     "7",  "8",    "9",   "*", "#"};
    return names[unsigned(last)];
  }
  // One character per physical key, in the same groups as the front panel.
  void progress(char (&out)[20]) const {
    constexpr Key order[] = {Key::Up,   Key::Left, Key::Ok,  Key::Right,
                             Key::Back, Key::Down, Key::Del, Key::D1,
                             Key::D2,   Key::D3,   Key::D4,  Key::D5,
                             Key::D6,   Key::D7,   Key::D8,  Key::D9,
                             Key::Star, Key::D0,   Key::Hash};
    constexpr char labels[] = "^<O>BVX123456789*0#";
    for (unsigned i = 0; i < total; ++i)
      out[i] = tested(order[i]) ? labels[i] : '.';
    out[total] = 0;
  }
};
} // namespace handheld
