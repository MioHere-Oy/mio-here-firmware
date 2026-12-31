#include "BusinessMenu.h"
#include "HomeMenu.h"
#include "OledRenderer.h"
#include "Ui.h"
#include <assert.h>
#include <stdio.h>
using namespace handheld;
static u8g2_t oled{};
static uint8_t buffer[1024]{};
static void save(const char *file) {
  FILE *out = fopen(file, "wb");
  assert(out);
  assert(fwrite(buffer, 1, sizeof(buffer), out) == sizeof(buffer));
  fclose(out);
}
int main() {
  u8x8_display_info_t info{};
  info.pixel_width = 128;
  info.pixel_height = 64;
  info.tile_width = 16;
  info.tile_height = 8;
  u8g2_GetU8x8(&oled)->display_info = &info;
  u8g2_SetupBuffer(&oled, buffer, 8, u8g2_ll_hvline_vertical_top_lsb, U8G2_R0);
  u8g2_SetFont(&oled, u8g2_font_6x10_tf);
  OledRenderer draw(&oled);
  View menu;
  HomeMenu home;
  home.press(Key::Down);
  home.paint(menu, {12, 3, 2, true, false, true, false});
  OledRenderer(&oled, false).paint(menu.rows, menu.focus);
  save("home.raw");
  assert(!strcmp(menu.rows[2], "All messages (12)") &&
         !strcmp(menu.rows[3], "Private chats (3)") &&
         !strcmp(menu.rows[4], "Signed feeds (2)"));
  for (unsigned language = 0; language < 2; ++language) {
    for (unsigned group = 0; group < 4; ++group) {
      assert(!home.press(Key(unsigned(Key::D1) + group)));
      assert(home.position() == 4 * group);
      for (int row = 0; row < 4; ++row) {
        View screen;
        screen.finnish = language;
        home.paint(screen, {24, 24, 32, true, false, true, false});
        assert(screen.focus == row + 1);
        const char *label = translate(language, home.entry().title);
        assert(!strncmp(screen.rows[screen.focus], label, strlen(label)));
        assert(strstr(screen.rows[0], "/4 >"));
        if (!group && row > 0)
          assert(strstr(screen.rows[screen.focus], row == 3 ? "(32)" : "(24)"));
        if (!row) {
          OledRenderer(&oled, false).paint(screen.rows, screen.focus);
          char name[32];
          snprintf(name, sizeof(name), "menu%u%u.raw", group, language);
          save(name);
        }
        assert(!home.press(Key::Down));
      }
    }
  }
  home.press(Key::Back);
  assert(home.position() == 0 && !home.press(Key::Left) &&
         home.position() == 12);
  home.press(Key::Down);
  home.press(Key::Right);
  assert(home.position() == 1 && home.entry().page == Page::Inbox);
  View node;
  node.line(0, "Helsinki long name");
  node.line(1, "Node 0123..4567");
  node.line(2, "#trail");
  node.line(3, "Hops 2");
  node.line(4, "DEL Ignore >Key");
  node.line(5, "< Label  OK Message");
  draw.paint(node.rows, -1, 7);
  assert((buffer[1] & 0xfc) == 0x20);
  save("node.raw");
  View msg;
  msg.line(0, "Chats 1/3 UTC");
  msg.line(1, "< 0123 Helsinki");
  assert(conversationPages("Meet at the station at 18:30?", 0, msg.rows + 2) ==
         1);
  assert(!strcmp(msg.rows[2], "Meet at the station") &&
         !strcmp(msg.rows[3], "at 18:30?"));
  msg.line(5, "15:13 Received");
  draw.conversation(msg.rows, "Meet at the station at 18:30?", 0, false);
  save("chat.raw");
  auto lit = [](unsigned x, unsigned y) {
    return (buffer[x + 128 * (y / 8)] & (1u << (y % 8))) != 0;
  };
  assert(lit(0, 20) && !lit(127, 20));
  msg.line(1, "> 0123 Helsinki");
  msg.line(5, "15:15 Toimitettu");
  draw.conversation(msg.rows, "Hyvää iltaa! 🐸", 0, true);
  save("mixed.raw");
  assert(!lit(0, 20) && lit(127, 20));
  for (const auto &entry : labels) {
    assert(u8g2_GetUTF8Width(&oled, entry.en) <= 128 &&
           u8g2_GetUTF8Width(&oled, entry.fi) <= 128);
  }
  unsigned longest = 0, id = 0;
  for (unsigned i = 0; i < avatarCount; ++i) {
    AvatarName name;
    avatarName(i, true, name);
    if (glyphs(name) > longest) {
      longest = glyphs(name);
      id = i;
    }
  }
  draw.picker(id, true, "");
  save("long.raw");
  draw.picker(7, false, "");
  save("frog.raw");
  uint8_t grid[4][20]{};
  grid[1][6] = 3;
  grid[2][7] = 2;
  grid[2][15] = 1;
  View map;
  map.line(0, "#hiking");
  map.line(5, "<1km> 6 OK Area");
  draw.density(map.rows, grid);
  save("heat.raw");
  Editor e;
  e.load("Helsinki");
  View compose;
  compose.compose(e, "#hiking", 120);
  compose.line(5, "Up Emoji  OK Send");
  draw.paint(compose.rows, -1);
  save("compose.raw");
  BusinessMenu advanced;
  MioHereBusinessSettings live;
  auto press = [&](Key key) { advanced.key(key, live, Timing{}); };
  auto preview = [&](const char *name, bool fi) {
    View v;
    v.finnish = fi;
    advanced.paint(v, {1024, 3002, 12, 367, 83464, 90876, 165730, 17132});
    draw.paint(v.rows, v.focus);
    save(name);
  };
  press(Key::Ok);
  press(Key::Ok);
  preview("routing.raw", false);
  live.floodMaxHops = 10;
  press(Key::Ok);
  preview("conflict.raw", true);
  press(Key::Back);
  press(Key::Down);
  press(Key::Ok);
  press(Key::Left);
  preview("schedule.raw", true);
  press(Key::Back);
  press(Key::Down);
  press(Key::Ok);
  press(Key::Right);
  preview("traffic.raw", false);
}
