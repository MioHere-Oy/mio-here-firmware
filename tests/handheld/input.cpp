#include "Feeds.h"
#include "Heatmap.h"
#include "Preferences.h"
#include "Ui.h"
#include <assert.h>
#include <string.h>
using namespace handheld;
int main() {
  constexpr Key expected[] = {Key::D1, Key::D2,   Key::D3, Key::D4,
                              Key::D5, Key::D6,   Key::D7, Key::D8,
                              Key::D9, Key::Star, Key::D0, Key::Hash};
  int count = 0;
  for (int code = 0; code < 128; ++code) {
    assert(matrixKey(code) == Key::None);
    Key k = matrixKey(128 + code);
    if (k != Key::None) {
      assert(count < 12 && k == expected[count]);
      ++count;
    }
  }
  assert(count == 12 && matrixKey(0x80 | 31) == Key::None);
  Debounce d;
  assert(!d.pressed(true, 0xfffffff0));
  assert(d.pressed(true, 12));
  assert(!d.pressed(true, 60));
  assert(!d.pressed(false, 90) && !d.pressed(false, 120));
  assert(!d.pressed(true, 130) && d.pressed(true, 156));
  Editor e;
  e.edit(Key::D4, 1);
  e.edit(Key::D4, 101);
  e.edit(Key::D4, 901);
  e.edit(Key::D4, 1001);
  e.edit(Key::D4, 1101);
  assert(!strcmp(e.text(), "hi"));
  e.edit(Key::Left, 1200);
  e.edit(Key::D2, 1300);
  assert(!strcmp(e.text(), "hai"));
  e.edit(Key::Del, 1400);
  assert(!strcmp(e.text(), "hi"));
  e.clear();
  e.edit(Key::Hash, 1);
  e.edit(Key::Hash, 2);
  for (int i = 0; i < 120; ++i)
    assert(e.edit(Key::D8, 3 + i));
  assert(!e.edit(Key::D9, 500) && e.length() == 120 && strlen(e.text()) == 120);
  View view;
  view.compose(e, "Message", 120);
  assert(view.rows[3][19] == '_');
  Preferences privacy;
  assert(!privacy.shares("hiking"));
  assert(privacy.toggleShare("hiking") && privacy.shares("hiking"));
  assert(!privacy.shares("cycling"));
  assert(privacy.toggleShare("a") && privacy.toggleShare("b") &&
         privacy.toggleShare("c"));
  assert(!privacy.toggleShare("fifth"));
  assert(privacy.toggleShare("hiking") && !privacy.shares("hiking"));
  assert(privacy.toggleShare("fifth"));
  uint8_t x[8] = {1, 2, 3, 4}, y[8] = {1, 2, 3, 5};
  assert(privacy.toggleIgnore(x) && privacy.ignores(x) && !privacy.ignores(y));
  assert(privacy.toggleIgnore(y) && privacy.toggleIgnore(x));
  assert(!privacy.ignores(x) && privacy.ignores(y));
  Feeds feeds;
  assert(!feeds.add("not a key"));
  const char *key =
      "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  assert(feeds.add(key) && !feeds.add(key));
  uint8_t packet[94] = {'I', 'H', 1, 3};
  packet[28] = 1;
  packet[29] = 'X';
  packet[24] = 7;
  auto deny = [](auto...) { return false; };
  auto accept = [](auto...) { return true; };
  assert(!feeds.accept(packet, 94, 100, deny) && !feeds.sources[0].seen);
  assert(!feeds.accept(packet, 93, 100, accept));
  assert(feeds.accept(packet, 94, 100, accept));
  assert(!strcmp(feeds.sources[0].text, "X"));
  assert(!feeds.accept(packet, 94, 100, accept));
  feeds.remove(0);
  assert(!feeds.count && !feeds.accept(packet, 94, 100, accept));
  Heatmap map;
  uint8_t grid[4][20]{};
  uint8_t area[29] = {'I', 'H', 1, 5, 1,   0,   0,   0,   0,    0,
                      0,   0,   1, 0, 0,   0,   1,   0,   0x10, 0x27,
                      1,   0,   1, 5, 't', 'r', 'a', 'i', 'l'};
  assert(map.observe(area, sizeof(area), 100));
  assert(!map.observe(area, sizeof(area), 101));
  assert(map.project("trail", 101, 1, grid) == 1 && grid[2][10] == 1);
  assert(!map.project("other", 101, 1, grid));
  area[4] = 2;
  assert(map.observe(area, sizeof(area), 102));
  assert(map.project("trail", 103, 5, grid) == 2 && grid[2][10] == 2);
  area[12] = 2;
  area[16] = 0;
  assert(map.observe(area, 17, 104));
  area[16] = 1;
  area[12] = 1;
  assert(!map.observe(area, sizeof(area), 105));
  assert(map.project("trail", 105, 1, grid) == 1);
  assert(!map.project("trail", 1000, 1, grid));
  area[17] = 4;
  assert(!map.observe(area, sizeof(area), 1001));
  ScreenTimer screen;
  assert(screen.update(59999, Key::None) == ScreenTimer::Idle);
  assert(screen.update(60000, Key::None) == ScreenTimer::Sleep);
  assert(screen.update(70000, Key::Ok) == ScreenTimer::Wake);
  assert(screen.update(71000, Key::Ok) == ScreenTimer::Dispatch);
  assert(screen.update(0xfffffff0, Key::Del) == ScreenTimer::Dispatch);
  assert(screen.update(20, Key::None) == ScreenTimer::Idle);
  assert(screen.update(60000, Key::None) == ScreenTimer::Sleep);
  Inbox<2> box;
  auto &m = box.push();
  m.state = Message::Pending;
  m.ack = 42;
  m.deadline = 15;
  box.expire(0xfffffff0);
  box.acknowledge(43);
  assert(m.state == Message::Pending);
  box.acknowledge(42);
  box.expire(16);
  assert(m.state == Message::Delivered);
  auto &n = box.push();
  n.state = Message::Pending;
  n.deadline = 100;
  box.expire(100);
  assert(n.state == Message::Unconfirmed);
  box.push();
  assert(box.size == 2 && box.newest(1).state == Message::Unconfirmed);
}
