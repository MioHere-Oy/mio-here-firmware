#pragma once
#include "Avatars.h"
#include "Input.h"
#include "KeyCheck.h"
#include "MapSheet.h"
#include "MessageLayout.h"
#include "PanelGate.h"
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
  DeleteGesture del;
  bool backGpio = false;
  bool screen = false, keypad = false, asleep = false;
  uint8_t oledAddress = 0;
  PanelGate gate;
  // U8g2's default callback discards Wire.endTransmission() errors.
  static bool &failed() {
    static bool flag = false;
    return flag;
  }
  static uint8_t checkedWrite(u8x8_t *display, uint8_t op, uint8_t n,
                              void *ptr) {
    if (failed())
      return 0;
    if (op == U8X8_MSG_BYTE_END_TRANSFER)
      failed() = Wire.endTransmission() != 0;
    else if (op == U8X8_MSG_BYTE_SEND)
      failed() = Wire.write(static_cast<uint8_t *>(ptr), n) != n;
    else
      return u8x8_byte_arduino_hw_i2c(display, op, n, ptr);
    return !failed();
  }
  void lost() {
    screen = false;
    gate.reset();
  }
  bool probe(uint8_t addr) {
    Wire.beginTransmission(addr);
    Wire.write(uint8_t(0));
    Wire.write(uint8_t(0xe3)); // command mode, NOP
    return Wire.endTransmission() == 0;
  }
  void present() {
    oled.sendBuffer();
    if (failed())
      lost();
    else
      gate.frame(true);
  }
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
      if (!probe(addr))
        continue;
      failed() = false;
      oled.getU8x8()->byte_cb = checkedWrite;
      oled.setI2CAddress(addr << 1);
      oled.setBusClock(400000);
      oled.begin();
      oled.setFont(u8g2_font_6x10_tf);
      if (asleep)
        oled.setPowerSave(1);
      if (failed())
        continue;
      oledAddress = addr;
      gate.reset();
      screen = true;
      break;
    }
  }

public:
  void begin() {
    // The USER key is wired to NFC1. Do not change UICR or sample a
    // disconnected digital input when antenna protection is selected.
    backGpio = (NRF_UICR->NFCPINS & UICR_NFCPINS_PROTECT_Msk) == 0;
    for (auto pin : pins)
      if (pin != 9 || backGpio)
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
    Key key = Key::None;
    bool down = false, queued = false, delPressed = false;
    for (unsigned i = 0; i < sizeof(pins); ++i) {
      if (pins[i] == 9 && !backGpio)
        continue;
      bool held = !digitalRead(pins[i]);
      down |= held;
      if (buttons[i].pressed(held, now)) {
        if (Key(i + 1) == Key::Del)
          delPressed = true;
        else if (key == Key::None)
          key = Key(i + 1);
      }
    }
    if (keypad) {
      int count = readReg(3);
      if (count < 0) {
        keypad = false;
      } else if (count & 15) {
        queued = true;
        int event = readReg(4);
        if (event < 0 || ((count & 15) == 1 && !writeReg(2, 1)))
          keypad = false;
        else if (key == Key::None)
          key = matrixKey(event);
      }
    }
    if (!screen || (!asleep && !gate.sample(now, down, queued))) {
      del.reset();
      return Key::None;
    }
    if (asleep) {
      if (delPressed)
        key = Key::Del;
    } else
      key = del.update(now, delPressed, buttons[unsigned(Key::Del) - 1].stable,
                       key);
    if (key == Key::None)
      return key;
    if (!probe(oledAddress)) {
      lost();
      return Key::None;
    }
    return key;
  }
  bool physicalBack() const { return backGpio; }
  bool matrixReady() const { return keypad; }
  bool available() const { return screen; }
  void sleep(bool enabled) {
    del.reset();
    asleep = enabled;
    gate.reset();
    if (screen) {
      oled.setPowerSave(enabled ? 1 : 0);
      if (failed())
        lost();
    }
  }
  void density(const char rows[6][rowBytes], const uint8_t (&grid)[4][20],
               const MapSheet *sheet = nullptr, int left = 0, int top = 0,
               unsigned selected = 0) {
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
        if (sheet && sheet->pixel(x + left, y + top))
          oled.drawPixel(x, y + 11);
        if (level > threshold[y % 4][x % 4] * 16)
          oled.drawPixel(x, y + 11);
      }
    if (sheet) {
      for (unsigned i = 0; i < sheet->count(); ++i) {
        auto p = sheet->place(i);
        int x = int(p[0]) - left, y = int(p[1]) - top;
        if (x < 0 || x >= 120 || y < 0 || y >= 40)
          continue;
        oled.setDrawColor(0);
        oled.drawDisc(x + 1, y + 11, 2);
        oled.setDrawColor(1);
        oled.drawCircle(x + 1, y + 11, 2);
        if (selected == i + 1)
          oled.drawCircle(x + 1, y + 11, 4);
      }
    }
    for (int y = 0; y < 40; ++y)
      for (int x = 0; x < 4; ++x)
        if (40 - y > threshold[y % 4][x] * 5 / 2)
          oled.drawPixel(124 + x, y + 11);
    present();
  }
  void mixedText(const char rows[6][rowBytes], const char *text,
                 unsigned cursor, unsigned page, bool editing) {
    if (!screen)
      return;
    oled.clearBuffer();
    oled.drawUTF8(1, 9, rows[0]);
    if (!editing)
      oled.drawUTF8(1, 19, rows[1]);
    MessageLayout layout(
        text, cursor, page,
        [&](unsigned x, unsigned line, unsigned id, const char *latin) {
          int y = (editing ? 11 : 20) + int(line) * 16;
          if (id)
            oled.drawXBMP(1 + x, y, 16, 16, avatarPicture(id));
          else
            oled.drawUTF8(1 + x, y + 11, latin);
        });
    if (editing)
      oled.drawUTF8(1, 51, rows[4]);
    oled.drawUTF8(1, 62, rows[5]);
    present();
  }
  void picker(unsigned id, bool fi, const char *status) {
    if (!screen)
      return;
    oled.clearBuffer();
    char title[rowBytes];
    AvatarName label;
    avatarName(id, fi, label);
    const unsigned lines = (glyphs(label) + 20) / 21;
    snprintf(title, sizeof(title), "%s %u/%u", fi ? "Kuvake" : "Avatar", id,
             avatarCount - 1);
    oled.drawUTF8(1, 9, *status ? status : title);
    for (int i = -2; i <= 2; ++i) {
      unsigned n = (int(id) + int(avatarCount) + i) % int(avatarCount);
      int x = 56 + 24 * i;
      oled.drawXBMP(x, 14, 16, 16, avatarPicture(n));
    }
    oled.drawFrame(53, 11, 22, 22);
    for (unsigned line = 0; line < lines; ++line) {
      slice(title, label, line * 21, 21);
      int x = (128 - 6 * int(glyphs(title))) / 2;
      oled.drawUTF8(x, 41 + 10 * line, title);
    }
    if (lines < 3)
      oled.drawUTF8(1, 61,
                    fi ? "*# Ryhmä  OK Valitse" : "*# Group   OK Select");
    present();
  }
  void paint(const char rows[6][rowBytes], int focus, unsigned avatar = 0) {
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
    if (avatar) {
      oled.setDrawColor(0);
      oled.drawBox(110, 1, 18, 18);
      oled.setDrawColor(1);
      oled.drawXBMP(111, 2, 16, 16, avatarPicture(avatar));
    }
    present();
  }
};
} // namespace handheld
