#include "BusinessMenu.h"
#include "Discovery.h"
#include <assert.h>
using namespace handheld;
int main() {
  Timing options;
  BusinessMenu menu;
  MioHereBusinessSettings live;
  auto press = [&](Key k) { return menu.key(k, live, options); };
  press(Key::Ok);
  press(Key::Star);
  assert(menu.routing.floodMaxHops == 54 && live.floodMaxHops == 64);
  press(Key::Ok);
  live.floodMaxHops = 10;
  assert(press(Key::Ok) == BusinessMenu::None);
  View conflict;
  menu.paint(conflict, {});
  assert(!strcmp(conflict.rows[0], "Routing changed"));
  press(Key::Ok);
  assert(menu.routing.floodMaxHops == 10);
  press(Key::D0);
  press(Key::Ok);
  press(Key::Back);
  assert(live.floodMaxHops == 10 && menu.routing.floodMaxHops == 64);
  press(Key::Ok);
  assert(press(Key::Ok) == BusinessMenu::SaveRouting);
  menu.saved();
  press(Key::Down);
  press(Key::Ok);
  press(Key::Left);
  assert(menu.timing.interval() == 300);
  press(Key::Down);
  press(Key::Left);
  assert(menu.timing.window() == 600 && options.window() == 120);
  press(Key::Ok);
  assert(press(Key::Ok) == BusinessMenu::SaveTiming);
  menu.saved();
  press(Key::Down);
  press(Key::Ok);
  View v;
  menu.paint(v, {123, 456, 7, 8, 9, 10, 11, 12});
  assert(strstr(v.rows[1], "123") && strstr(v.rows[2], "456"));
  press(Key::Right);
  menu.paint(v, {123, 456, 7, 8, 9, 10, 11, 12});
  assert(strstr(v.rows[3], "11 ms"));
  assert(press(Key::Back) == BusinessMenu::None);
  assert(press(Key::Back) == BusinessMenu::Close);
  for (unsigned i = 0; i < 4; ++i) {
    options.announce = i;
    assert(options.valid());
    auto ms = options.interval() * 1000;
    assert(options.delayMs(0) == ms - ms / 5);
    assert(options.delayMs(options.spreadMs() * 2) == ms + ms / 5);
  }
  Observations<2> seen;
  uint8_t frame[19] = {'I', 'H', 1, 1, 1};
  frame[16] = 1;
  frame[17] = 1;
  frame[18] = 'x';
  assert(seen.observe(frame, sizeof(frame), 100, 100));
  assert(!seen.count("x", 220));
  seen.window(300);
  assert(seen.count("x", 399) && !seen.count("x", 400));
  seen.window(600);
  assert(seen.count("x", 699) && !seen.count("x", 700));
}
