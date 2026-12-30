#pragma once
#include <stdint.h>
namespace handheld {
// Require a completed frame and a quiet interval before accepting keys after
// boot, a panel fault or wake. A held OK or queued matrix press cannot confirm.
class PanelGate {
  bool painted = false, armed = false, quiet = false;
  uint32_t since = 0;

public:
  void reset() { painted = armed = quiet = false; }
  void frame(bool success) {
    if (success)
      painted = true;
    else
      reset();
  }
  bool sample(uint32_t now, bool anyDown, bool queued) {
    if (armed)
      return true;
    if (!painted || anyDown || queued) {
      quiet = false;
      return false;
    }
    if (!quiet) {
      since = now;
      quiet = true;
    }
    if (uint32_t(now - since) >= 50)
      armed = true;
    return false;
  }
};
} // namespace handheld
