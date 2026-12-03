#pragma once
#include <stdint.h>
class MioHereForegroundLease {
  uint8_t mode_=0;
  uint32_t updated=0, pending_since=0;
  bool pending=false;
public:
  static constexpr uint32_t timeout=6000;
  // Mode 1 retains the Android/foreground heartbeat. Mode 2 permits an idle,
  // secured BLE connection to wait for a Core Bluetooth wake event. A pending
  // transport batch still has a hard deadline; it is never a history inbox.
  bool select(uint8_t mode, uint32_t now) {
    if(mode>2)return false;
    if(mode==0){stop();return true;}
    if(mode!=mode_)pending=false;
    mode_=mode;
    if(mode==1)updated=now;
    return true;
  }
  uint8_t mode() const {return mode_;}
  bool eventMode() const {return mode_==2;}
  bool pendingDelivery() const {return pending;}
  void touch(uint32_t now) {select(1,now);}
  void stop() {mode_=0;pending=false;}
  bool expired(uint32_t now) const {
    return (mode_==1 && uint32_t(now-updated)>=timeout) ||
      (mode_==2 && pending && uint32_t(now-pending_since)>=timeout);
  }
  bool active(uint32_t now) const {return mode_!=0 && !expired(now);}
  bool beginDelivery(uint32_t now) {
    if(!active(now))return false;
    if(eventMode() && !pending){pending=true;pending_since=now;}
    return true;
  }
  bool readable(uint32_t now) const {
    return active(now) && (!eventMode() || pending);
  }
  void drained() {pending=false;}
};
