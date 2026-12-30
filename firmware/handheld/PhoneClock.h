#pragma once
#include <stdint.h>

namespace handheld {
// Advance from raw scheduler ticks. Converting to milliseconds before
// subtracting loses the actual wrap period on the 1024 Hz nRF52 scheduler.
template <unsigned Hz> class PhoneClock {
  static_assert(Hz > 0, "Invalid scheduler frequency");
  uint32_t previous = 0, anchor = 0;
  uint64_t ticks = 0, synced = 0;
  uint64_t extended(uint32_t sample) const {
    return ticks + uint32_t(sample - previous);
  }

public:
  // Called by the board loop at least once per scheduler wrap.
  void tick(uint32_t sample) {
    ticks = extended(sample);
    previous = sample;
  }
  bool sync(uint32_t utc, uint32_t sample) {
    if (!utc)
      return false;
    tick(sample);
    synced = ticks;
    anchor = utc;
    return true;
  }
  uint32_t now(uint32_t sample) const {
    if (!anchor)
      return 0;
    const uint64_t result = anchor + (extended(sample) - synced) / Hz;
    return result > UINT32_MAX ? 0 : uint32_t(result);
  }
  uint32_t age(uint32_t sample) const {
    return now(sample) ? uint32_t((extended(sample) - synced) / Hz)
                       : UINT32_MAX;
  }
  uint32_t uptime(uint32_t sample) const {
    return uint32_t(extended(sample) / Hz);
  }
  uint32_t milliseconds(uint32_t sample) const {
    return uint32_t(extended(sample) * 1000 / Hz);
  }
};
} // namespace handheld
