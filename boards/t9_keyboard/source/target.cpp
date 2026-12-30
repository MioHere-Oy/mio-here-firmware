#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <helpers/ArduinoHelpers.h>

#include "target.h"

KeyboardT9Board board;
RADIO_CLASS radio =
    new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, SPI);
WRAPPER_CLASS radio_driver(radio, board);
VolatileRTCClock fallback_clock;
AutoDiscoverRTCClock rtc_clock(fallback_clock);
EnvironmentSensorManager sensors;

namespace {
constexpr uint8_t buzzerPin = 33; // P1.01, BEE_EN via the transistor driver.
}
void KeyboardT9Board::notifyMessage() { tone(buzzerPin, 2100, 85); }
void KeyboardT9Board::begin() {
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);
  NRF52BoardDCDC::begin();
  pinMode(PIN_VBAT_READ, INPUT);
  Wire.begin();
  pinMode(SX126X_POWER_EN, OUTPUT);
  digitalWrite(SX126X_POWER_EN, HIGH);
  delay(10);
}

uint16_t KeyboardT9Board::getBattMilliVolts() {
  analogReference(AR_INTERNAL_3_0);
  analogReadResolution(12);
  // R6=1 MΩ and R7=1.5 MΩ: high impedance and a 5/3 scale factor.
  analogSampleTime(40);
  constexpr uint32_t samples = 8;
  uint32_t total = 0;
  for (uint32_t i = 0; i < samples; ++i) {
    total += analogRead(PIN_VBAT_READ);
  }
  return (total * 5000 + samples * 2048) / (samples * 4096);
}

bool radio_init() {
  rtc_clock.begin(Wire);
  return radio.std_init(&SPI);
}

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);
}
