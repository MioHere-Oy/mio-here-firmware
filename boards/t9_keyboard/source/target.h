#pragma once

#include <Mesh.h>
#include <helpers/NRF52Board.h>
#include <helpers/radiolib/CustomSX1262Wrapper.h>
#include <helpers/sensors/EnvironmentSensorManager.h>

class KeyboardT9Board : public NRF52BoardDCDC {
public:
  KeyboardT9Board() : NRF52Board("MioHere T9 OTA") {}
  void begin() override;
  void notifyMessage();
  uint16_t getBattMilliVolts() override;
  const char *getManufacturerName() const override {
    return "MioHere T9 Keyboard";
  }
};

extern KeyboardT9Board board;
extern WRAPPER_CLASS radio_driver;
class KeyboardClock final : public mesh::RTCClock {
public:
  uint32_t getCurrentTime() override;
  // Do not accept clock hints from contacts, network traffic or RTC probes.
  void setCurrentTime(uint32_t) override {}
  void tick() override;
};
extern KeyboardClock rtc_clock;
extern EnvironmentSensorManager sensors;

bool radio_init();
mesh::LocalIdentity radio_new_identity();
