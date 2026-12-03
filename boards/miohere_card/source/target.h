#pragma once
#include <helpers/NRF52Board.h>
#include <helpers/ArduinoHelpers.h>
#include <helpers/radiolib/CustomSX1262Wrapper.h>
#include <helpers/sensors/EnvironmentSensorManager.h>
class MioHereCardBoard : public NRF52BoardDCDC {
 public:
  MioHereCardBoard():NRF52Board("MioHere Card OTA") {}
  void begin() override;
  uint16_t getBattMilliVolts() override;
  const char* getManufacturerName() const override {return "MioHere Card";}
};
extern MioHereCardBoard board;
extern WRAPPER_CLASS radio_driver;
extern VolatileRTCClock rtc_clock;
// No I2C/GPS peripherals are fitted in the supplied headless Card schematic.
// Override the generic manager's unconditional bus scan.
class MioHereCardSensors : public EnvironmentSensorManager {
 public: bool begin() override {return true;}
};
extern MioHereCardSensors sensors;
bool radio_init();
mesh::LocalIdentity radio_new_identity();
