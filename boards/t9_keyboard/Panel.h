#pragma once
#include "Input.h"
#include "Text.h"
#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

namespace handheld {
class Panel {
#ifdef T9_OLED_SH1106
  U8G2_SH1106_128X64_NONAME_F_HW_I2C oled{U8G2_R0, U8X8_PIN_NONE};
#else
  U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled{U8G2_R0, U8X8_PIN_NONE};
#endif
  static constexpr uint8_t address = 0x34;
  static constexpr uint8_t pins[] = {28, 4, 30, 31, 26, 9, 21};
  Debounce buttons[7];
  bool screen = false, keypad = false;
  uint32_t lastPoll = 0, retry = 0;
  bool writeReg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
  }
  int readReg(uint8_t reg) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) ||
        Wire.requestFrom(address, uint8_t(1)) != 1)
      return -1;
    return Wire.read();
  }
  void detect() {
    if (!keypad)
      keypad = writeReg(0x1d, 0x17) && writeReg(0x1e, 0x07) &&
               writeReg(0x1f, 0) && writeReg(0x01, 1) && writeReg(0x02, 0x1f);
    if (screen)
      return;
    for (int addr = 0x3c; addr <= 0x3d; ++addr) {
      Wire.beginTransmission(addr);
      if (Wire.endTransmission())
        continue;
      oled.setI2CAddress(addr << 1);
      oled.setBusClock(400000);
      oled.begin();
      oled.setFont(u8g2_font_6x10_tf);
      screen = true;
      break;
    }
  }

public:
  void begin() {
    for (auto pin : pins)
      pinMode(pin, INPUT_PULLUP);
    pinMode(20, INPUT_PULLUP);
    pinMode(19, OUTPUT);
    digitalWrite(19, LOW);
    delayMicroseconds(50);
    digitalWrite(19, HIGH);
    delay(2);
    detect();
  }
  Key poll(uint32_t now) {
    if (uint32_t(now - lastPoll) < 10)
      return Key::None;
    lastPoll = now;
    if ((!keypad || !screen) && uint32_t(now - retry) >= 3000) {
      retry = now;
      detect();
    }
    for (unsigned i = 0; i < sizeof(pins); ++i)
      if (buttons[i].pressed(!digitalRead(pins[i]), now))
        return Key(i + 1);
    if (!keypad)
      return Key::None;
    int count = readReg(3);
    if (count < 0) {
      keypad = false;
      return Key::None;
    }
    if (!(count & 15))
      return Key::None;
    int event = readReg(4);
    if ((count & 15) == 1)
      writeReg(2, 1);
    return event < 0 ? Key::None : matrixKey(event);
  }
  void sleep(bool enabled) {
    if (screen)
      oled.setPowerSave(enabled ? 1 : 0);
  }
  void density(const char rows[6][rowBytes], const uint8_t (&grid)[4][20]) {
    if (!screen)
      return;
    oled.clearBuffer();
    oled.drawUTF8(1, 9, rows[0]);
    oled.drawUTF8(1, 61, rows[5]);
    // Ordered dithering on a monochrome panel, with overlapping radial kernels.
    constexpr uint8_t threshold[4][4] = {
        {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    for (int y = 0; y < 40; ++y)
      for (int x = 0; x < 120; ++x) {
        unsigned level = 0;
        for (int j = max(0, y / 10 - 1); j <= min(3, y / 10 + 1); ++j)
          for (int i = max(0, x / 6 - 2); i <= min(19, x / 6 + 2); ++i) {
            if (!grid[j][i])
              continue;
            int dx = x - i * 6 - 3, dy = y - j * 10 - 5;
            int weight = 100 - dx * dx - dy * dy;
            if (weight > 0)
              level += weight * grid[j][i];
          }
        if (level > threshold[y % 4][x % 4] * 16)
          oled.drawPixel(x, y + 11);
      }
    for (int y = 0; y < 40; ++y)
      for (int x = 0; x < 4; ++x)
        if (40 - y > threshold[y % 4][x] * 5 / 2)
          oled.drawPixel(124 + x, y + 11);
    oled.sendBuffer();
  }
  void paint(const char rows[6][rowBytes], int focus) {
    if (!screen)
      return;
    oled.clearBuffer();
    for (int i = 0; i < 6; ++i) {
      if (i == focus) {
        oled.drawBox(0, i * 10 + 1, 128, 10);
        oled.setDrawColor(0);
      }
      oled.drawUTF8(1, i * 10 + 9, rows[i]);
      oled.setDrawColor(1);
    }
    oled.sendBuffer();
  }
};
} // namespace handheld
