#pragma once
#include "Avatars.h"
#include "MapSheet.h"
#include "MessageLayout.h"
#include <clib/u8g2.h>
#include <stdio.h>
namespace handheld {
// Renders only into the caller's framebuffer. No bus or pin dependencies.
class OledRenderer {
  u8g2_t *oled;
  bool back;
  void header(const char *text, int baseline, bool avatar = false) {
    if (!back) {
      u8g2_DrawUTF8(oled, 1, baseline, text);
      return;
    }
    // Match the bent arrow printed directly above the 1 key.
    static constexpr uint8_t arrow[] = {0x80,0x84,0x82,0xff,0x02,0x04};
    u8g2_DrawXBMP(oled, 1, 2, 8, 6, arrow);
    const bool compact = glyphs(text) > (avatar ? 16u : 19u);
    if (compact)
      u8g2_SetFont(oled, u8g2_font_5x8_tf);
    u8g2_DrawUTF8(oled, 11, baseline, text);
    if (compact)
      u8g2_SetFont(oled, u8g2_font_6x10_tf);
  }

public:
  explicit OledRenderer(u8g2_t *display, bool showBack = true)
      : oled(display), back(showBack) {}
  void density(const char rows[6][rowBytes], const uint8_t (&grid)[4][20],
               const MapSheet *sheet = nullptr, int left = 0, int top = 0,
               unsigned selected = 0) {
    u8g2_ClearBuffer(oled);
    header(rows[0], 9);
    u8g2_DrawUTF8(oled, 1, 61, rows[5]);
    // Ordered dithering on a monochrome panel, with overlapping radial kernels.
    constexpr uint8_t threshold[4][4] = {
        {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    for (int y = 0; y < 40; ++y)
      for (int x = 0; x < 120; ++x) {
        unsigned level = 0;
        for (int j = (y / 10 > 0 ? y / 10 - 1 : 0);
             j <= (y / 10 < 3 ? y / 10 + 1 : 3); ++j)
          for (int i = (x / 6 > 1 ? x / 6 - 2 : 0);
               i <= (x / 6 < 18 ? x / 6 + 2 : 19); ++i) {
            if (!grid[j][i])
              continue;
            int dx = x - i * 6 - 3, dy = y - j * 10 - 5;
            int weight = 100 - dx * dx - dy * dy;
            if (weight > 0)
              level += weight * grid[j][i];
          }
        if (sheet && sheet->pixel(x + left, y + top))
          u8g2_DrawPixel(oled, x, y + 11);
        if (level > threshold[y % 4][x % 4] * 16)
          u8g2_DrawPixel(oled, x, y + 11);
      }
    if (sheet) {
      for (unsigned i = 0; i < sheet->count(); ++i) {
        auto p = sheet->place(i);
        int x = int(p[0]) - left, y = int(p[1]) - top;
        if (x < 0 || x >= 120 || y < 0 || y >= 40)
          continue;
        u8g2_SetDrawColor(oled, 0);
        u8g2_DrawDisc(oled, x + 1, y + 11, 2, U8G2_DRAW_ALL);
        u8g2_SetDrawColor(oled, 1);
        u8g2_DrawCircle(oled, x + 1, y + 11, 2, U8G2_DRAW_ALL);
        if (selected == i + 1)
          u8g2_DrawCircle(oled, x + 1, y + 11, 4, U8G2_DRAW_ALL);
      }
    }
    for (int y = 0; y < 40; ++y)
      for (int x = 0; x < 4; ++x)
        if (40 - y > threshold[y % 4][x] * 5 / 2)
          u8g2_DrawPixel(oled, 124 + x, y + 11);
  }
  void conversation(const char rows[6][rowBytes], const char *text,
                    unsigned page, bool outgoing) {
    u8g2_ClearBuffer(oled);
    header(rows[0], 8);
    u8g2_DrawUTF8(oled, 1, 18, rows[1]);
    unsigned width = 0, lines = 0;
    auto measure = [&](unsigned x, unsigned y, unsigned icon, const char *) {
      unsigned end = x + (icon ? 16 : 6);
      if (width < end)
        width = end;
      lines = y + 1;
    };
    MessageLayout layout(text, ~0u, page, measure);
    if (!layout.mixed) {
      width = 0;
      lines = 0;
      for (unsigned i = 0; i < 3; ++i) {
        unsigned size = glyphs(rows[i + 2]) * 6;
        if (size > width)
          width = size;
        if (size)
          lines = i + 1;
      }
    }
    unsigned height = lines * (layout.mixed ? 16 : 10) + 2;
    unsigned left = outgoing ? 128 - width - 6 : 0;
    if (layout.mixed) {
      MessageLayout paint(
          text, ~0u, page,
          [&](unsigned x, unsigned y, unsigned icon, const char *latin) {
            if (icon)
              u8g2_DrawXBMP(oled, left + 3 + x, 21 + 16 * y, 16, 16,
                            avatarPicture(icon));
            else
              u8g2_DrawUTF8(oled, left + 3 + x, 32 + 16 * y, latin);
          });
    } else {
      for (unsigned i = 0; i < lines; ++i)
        u8g2_DrawUTF8(oled, left + 3, 28 + 10 * i, rows[i + 2]);
    }
    if (outgoing) {
      u8g2_SetDrawColor(oled, 2);
      u8g2_DrawBox(oled, left, 20, width + 6, height);
      u8g2_SetDrawColor(oled, 1);
    } else
      u8g2_DrawFrame(oled, left, 20, width + 6, height);
    u8g2_DrawUTF8(oled, 1, 61, rows[5]);
  }
  void mixedText(const char rows[6][rowBytes], const char *text,
                 unsigned cursor, unsigned page, bool editing) {
    u8g2_ClearBuffer(oled);
    header(rows[0], 9);
    if (!editing)
      u8g2_DrawUTF8(oled, 1, 19, rows[1]);
    MessageLayout layout(
        text, cursor, page,
        [&](unsigned x, unsigned line, unsigned id, const char *latin) {
          int y = (editing ? 11 : 20) + int(line) * 16;
          if (id)
            u8g2_DrawXBMP(oled, 1 + x, y, 16, 16, avatarPicture(id));
          else
            u8g2_DrawUTF8(oled, 1 + x, y + 11, latin);
        });
    if (editing)
      u8g2_DrawUTF8(oled, 1, 51, rows[4]);
    u8g2_DrawUTF8(oled, 1, 62, rows[5]);
  }
  void picker(unsigned id, bool fi, const char *status) {
    u8g2_ClearBuffer(oled);
    char title[rowBytes];
    AvatarName label;
    avatarName(id, fi, label);
    const unsigned lines = (glyphs(label) + 20) / 21;
    snprintf(title, sizeof(title), "%s %u/%u", fi ? "Kuvake" : "Avatar", id,
             avatarCount - 1);
    header(*status ? status : title, 9);
    for (int i = -2; i <= 2; ++i) {
      unsigned n = (int(id) + int(avatarCount) + i) % int(avatarCount);
      int x = 56 + 24 * i;
      u8g2_DrawXBMP(oled, x, 14, 16, 16, avatarPicture(n));
    }
    u8g2_DrawFrame(oled, 53, 11, 22, 22);
    for (unsigned line = 0; line < lines; ++line) {
      slice(title, label, line * 21, 21);
      int x = (128 - 6 * int(glyphs(title))) / 2;
      u8g2_DrawUTF8(oled, x, 41 + 10 * line, title);
    }
    if (lines < 3)
      u8g2_DrawUTF8(oled, 1, 61,
                    fi ? "*# Ryhmä  OK Valitse" : "*# Group   OK Select");
  }
  void paint(const char rows[6][rowBytes], int focus, unsigned avatar = 0) {
    u8g2_ClearBuffer(oled);
    for (int i = 0; i < 6; ++i) {
      if (i == focus) {
        u8g2_DrawBox(oled, 0, i * 10 + 1, 128, 10);
        u8g2_SetDrawColor(oled, 0);
      }
      char clipped[rowBytes];
      if (avatar && i < 2)
        slice(clipped, rows[i], 0, 18);
      if (i == 0)
        header(avatar ? clipped : rows[i], 9, avatar != 0);
      else
        u8g2_DrawUTF8(oled, 1, i * 10 + 9, avatar && i < 2 ? clipped : rows[i]);
      u8g2_SetDrawColor(oled, 1);
    }
    if (avatar) {
      u8g2_DrawXBMP(oled, 111, 2, 16, 16, avatarPicture(avatar));
    }
  }
};
} // namespace handheld
