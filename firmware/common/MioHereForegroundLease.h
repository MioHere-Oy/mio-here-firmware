#pragma once
#include <stdint.h>
class MioHereForegroundLease {
  bool enabled=false;
  uint32_t updated=0;
public:
  static constexpr uint32_t timeout=6000;
  void touch(uint32_t now) {updated=now;enabled=true;}
  void stop() {enabled=false;}
  bool expired(uint32_t now) const {return enabled && uint32_t(now-updated)>=timeout;}
  bool active(uint32_t now) const {return enabled && uint32_t(now-updated)<timeout;}
};
