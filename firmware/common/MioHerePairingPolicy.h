#pragma once
#include <stdint.h>

// Physical reset is deliberately distinct from software reset, watchdog and power-up.
class MioHerePairingPolicy {
 public:
  static constexpr uint32_t windowMs = 120000;
  static constexpr uint32_t attemptMs = 30000;
  static constexpr uint16_t noHandle = 0xffff;
  void begin(bool hasBond, uint32_t now) { owner_ = hasBond; opened_ = now; pending_ = noHandle; }
  bool window(uint32_t now) const { return !owner_ && uint32_t(now-opened_) < windowMs; }
  bool request(uint16_t handle, uint32_t now) {
    if (handle == noHandle || !window(now)) return false;
    if (pending_ != noHandle) return pending_ == handle && !expired(now);
    pending_ = handle; attempt_ = now; return true;
  }
  bool pending(uint16_t handle) const { return pending_ == handle && handle != noHandle; }
  bool expired(uint32_t now) const { return pending_ != noHandle && uint32_t(now-attempt_) >= attemptMs; }
  bool complete(uint16_t handle, bool success, bool stored, uint32_t now) {
    if (!pending(handle)) return false;
    const bool accepted = success && stored && !expired(now);
    pending_ = noHandle; if (accepted) owner_ = true;
    return accepted;
  }
  void disconnect(uint16_t handle) { if (pending(handle)) pending_=noHandle; }
  bool owner() const { return owner_; }
  static bool physicalReset(uint32_t reason) { return (reason & 1U) != 0; }
 private:
  bool owner_ = false;
  uint16_t pending_ = noHandle;
  uint32_t opened_ = 0, attempt_ = 0;
};
