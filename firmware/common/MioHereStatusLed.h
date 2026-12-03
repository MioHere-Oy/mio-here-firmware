#pragma once
#include <stdint.h>
inline bool miohereStatusLedOn(uint32_t now, bool enabled, bool advertising,
                              bool connected, bool recoveryRequired = false) {
  const uint32_t phase = now % 2000u;
  // Issuance recovery takes precedence over all Bluetooth states. `enabled`
  // describes the BLE interface, not whether the device has power.
  if (recoveryRequired) return phase < 100u || (phase >= 200u && phase < 300u);
  return enabled && advertising && !connected && phase < 100u;
}
