#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <helpers/ArduinoHelpers.h>

#include "KeyboardHooks.h"
#include "LinkStatus.h"
#include "PhoneClock.h"
#include "target.h"

KeyboardT9Board board;
RADIO_CLASS radio =
    new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, SPI);
WRAPPER_CLASS radio_driver(radio, board);
KeyboardClock rtc_clock;
namespace {
static_assert(sizeof(TickType_t) == 4, "Expected 32-bit RTOS ticks");
handheld::PhoneClock<configTICK_RATE_HZ> phone;
} // namespace
uint32_t KeyboardClock::getCurrentTime() {
  return phone.now(xTaskGetTickCount());
}
void KeyboardClock::tick() { phone.tick(xTaskGetTickCount()); }
bool handheld::syncClock(uint32_t utc) {
  const auto link = readLink();
  return link.storage && link.owner && link.connected &&
         phone.sync(utc, xTaskGetTickCount());
}
uint32_t handheld::syncAge() { return phone.age(xTaskGetTickCount()); }
uint32_t handheld::uptimeSeconds() { return phone.uptime(xTaskGetTickCount()); }
uint32_t handheld::elapsedMs() {
  return phone.milliseconds(xTaskGetTickCount());
}
extern "C" uint32_t miohere_keyboard_phone_utc() {
  return rtc_clock.getCurrentTime();
}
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

bool radio_init() { return radio.std_init(&SPI); }

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);
}
