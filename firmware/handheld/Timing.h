#pragma once
#include <stdint.h>
namespace handheld {
// Stored as indexes into the App's supported business timing choices.
struct Timing {
  uint8_t announce = 0, recent = 0;
  bool valid() const { return announce < 4 && recent < 3; }
  unsigned interval() const {
    constexpr unsigned values[] = {40, 60, 120, 300};
    return values[announce < 4 ? announce : 0];
  }
  unsigned window() const {
    constexpr unsigned values[] = {120, 300, 600};
    return values[recent < 3 ? recent : 0];
  }
  unsigned spreadMs() const { return interval() * 200; }
  unsigned delayMs(unsigned sample) const {
    return interval() * 1000 - spreadMs() + sample % (spreadMs() * 2 + 1);
  }
};
} // namespace handheld
