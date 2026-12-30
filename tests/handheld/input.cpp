#include "Alerts.h"
#include "Discovery.h"
#include "Feeds.h"
#include "HeardNodes.h"
#include "Heatmap.h"
#include "KeyCheck.h"
#include "PanelGate.h"
#include "Preferences.h"
#include "TagHistory.h"
#include "TagNodes.h"
#include "Threads.h"
#include "Ui.h"
#include <assert.h>
#include <string.h>
using namespace handheld;
int main() {
  Editor label;
  assert(label.load("Järvi") && label.cursor() == 6);
  assert(label.edit(Key::Del, 15, 16, true) && !strcmp(label.text(), "Järv"));
  assert(label.edit(Key::Left, 20, 16, true));
  assert(label.edit(Key::Left, 30, 16, true));
  assert(label.edit(Key::Del, 40, 16, true) && !strcmp(label.text(), "Jrv"));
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
  DeleteGesture del;
  assert(del.update(10, true, true, Key::None) == Key::None);
  assert(del.update(809, false, false, Key::None) == Key::Del);
  assert(del.update(820, false, false, Key::None) == Key::None);
  assert(del.update(1000, true, true, Key::None) == Key::None);
  assert(del.update(1800, false, true, Key::None) == Key::HoldDel);
  assert(del.update(2700, false, true, Key::None) == Key::None);
  assert(del.update(2900, false, false, Key::None) == Key::None);
  del.update(0xfffffff0, true, true, Key::None);
  assert(del.update(784, false, false, Key::None) == Key::HoldDel);
  del.update(1000, true, true, Key::None);
  del.reset();
  assert(del.update(1800, false, false, Key::None) == Key::None);
  del.update(2000, true, true, Key::None);
  assert(del.update(2100, false, true, Key::Left) == Key::None);
  assert(del.update(2200, false, false, Key::None) == Key::None);
  assert(del.update(2300, true, true, Key::Ok) == Key::None);
  assert(del.update(2400, false, false, Key::None) == Key::None);
  assert(del.update(2500, false, false, Key::Ok) == Key::Ok);
  KeyCheck check;
  check.record(Key::None);
  check.record(Key::HoldDel);
  assert(!check.count() && !strcmp(check.name(), "-"));
  for (unsigned i = 1; i <= 7; ++i)
    if (Key(i) != Key::Back)
      check.record(Key(i));
  for (auto k : expected) {
    check.record(k);
    check.record(k);
  }
  assert(check.count() == 18 && !check.tested(Key::Back));
  char sequence[20];
  check.progress(sequence);
  assert(!strcmp(sequence, "^<O>.VX123456789*0#"));
  check.record(Key::Back);
  assert(check.count() == 19 && !strcmp(check.name(), "BACK"));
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
  {
    Preferences selected;
    Selection interest;
    assert(interest.size == 1 && !interest.bytes[0]);
    assert(selected.toggleShare("trail") && selected.toggleShare("ski"));
    assert(selected.toggleShare("metro") && selected.toggleShare("walk"));
    interest.collect(selected,
                     [](auto tag) { return strcmp(tag, "metro") != 0; });
    assert(interest.bytes[0] == 3 && interest.contains("ski") &&
           interest.contains("trail") && interest.contains("walk") &&
           !interest.contains("metro"));
    uint8_t frame[85] = {'I', 'H', 1, 1, 1};
    memcpy(frame + 16, interest.bytes, interest.size);
    Observations<2> recent;
    assert(recent.observe(frame, 16 + interest.size, 100, 100));
    assert(recent.count("ski", 100) == 1 && recent.count("trail", 100) == 1);
    assert(!recent.observe(frame, 15 + interest.size, 101, 101));
    assert(recent.count("walk", 101) == 1);
    frame[4] = 2;
    assert(recent.observe(frame, 16 + interest.size, 102, 102));
    assert(recent.count("walk", 102) == 2);
    frame[4] = 1;
    frame[16] = 0;
    assert(recent.observe(frame, 17, 103, 103));
    frame[16] = 3;
    assert(!recent.observe(frame, 16 + interest.size, 104, 102));
    assert(!recent.observe(frame, 16 + interest.size, 104, 103));
    assert(recent.count("walk", 104) == 1);
    assert(recent.observe(frame, 16 + interest.size, 105, 105));
    assert(recent.count("walk", 105) == 2);
    recent.forget(frame + 4);
    assert(recent.count("walk", 221) == 1 && recent.count("walk", 222) == 0);
    for (unsigned i = 0; i < 4; ++i) {
      memset(selected.advertised[i], 'a' + i, 16);
      selected.advertised[i][16] = 0;
    }
    interest.collect(selected, [](auto) { return true; });
    assert(interest.bytes[0] == 4 && interest.size == 69);
    memcpy(frame + 16, interest.bytes, interest.size);
    assert(recent.observe(frame, sizeof(frame), 500, 500));
    assert(recent.count("aaaaaaaaaaaaaaaa", 500) == 1);
    assert(recent.count("dddddddddddddddd", 500) == 1);
  }
  Preferences consent;
  assert(!consent.commitShare("trail", [] { return false; }) &&
         !consent.shares("trail"));
  assert(consent.commitShare("trail", [] { return true; }) &&
         consent.shares("trail"));
  assert(!consent.commitShare("trail", [] { return false; }) &&
         consent.shares("trail"));
  assert(consent.commitShare("trail", [] { return true; }) &&
         !consent.shares("trail"));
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
  assert(!feeds.accept(packet, 94, 100, deny) && !feeds.sources[0].news.size());
  assert(!feeds.accept(packet, 93, 100, accept));
  assert(feeds.accept(packet, 94, 100, accept));
  assert(!strcmp(feeds.sources[0].news.at(0).text, "X"));
  assert(!feeds.accept(packet, 94, 100, accept));
  auto &news = feeds.sources[0].news;
  BulletinCursor cursor;
  assert(news.unread() == 1 && cursor.refresh(news) && cursor.sequence == 7);
  for (unsigned i = 8; i <= 10; i++) {
    packet[24] = i;
    packet[29] = 'a' + i;
    assert(feeds.accept(packet, 94, 101 + i, accept));
  }
  assert(cursor.refresh(news) && cursor.position == 3 && news.unread() == 4);
  news.at(cursor.position).unread = false;
  BulletinCursor another;
  assert(another.refresh(news) && another.sequence == 8);
  packet[24] = 11;
  assert(!feeds.accept(packet, 94, 200, deny) && cursor.refresh(news));
  assert(feeds.accept(packet, 94, 200, accept) && !cursor.refresh(news));
  assert(news.unread() == 4 && news.at(0).received == 200);
  assert(another.refresh(news) && another.position == 3);
  packet[24] = 10;
  assert(!feeds.accept(packet, 94, 201, accept) && news.size() == 4);
  uint8_t full[165] = {'I', 'H', 1, 3};
  full[24] = 12;
  full[28] = 72;
  memset(full + 29, 'z', 72);
  assert(feeds.accept(full, 165, 202, accept));
  assert(strlen(news.at(0).text) == 72);
  assert(feeds.add(
      "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"));
  auto failSave = []() { return false; };
  assert(!feeds.unsubscribe(0, failSave));
  assert(feeds.count == 2 && news.size() == 4 && news.at(0).seq == 12 &&
         feeds.sources[1].key[0] == 255);
  assert(!feeds.unsubscribe(1, failSave) && feeds.sources[1].key[0] == 255);
  assert(feeds.unsubscribe(0, []() { return true; }));
  assert(feeds.count == 1 && feeds.sources[0].key[0] == 255 &&
         !feeds.sources[1].news.size());
  feeds.remove(0);
  assert(news.size() == 0 && !news.unread());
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
  for (const auto &item : labels) {
    assert(glyphs(item.en) <= 21 && glyphs(item.fi) <= 21);
    assert(!strcmp(translate(true, item.en), item.fi));
  }
  char row[rowBytes];
  slice(row, "1234567890123456789äöå", 0, 20);
  assert(!strcmp(row, "1234567890123456789ä"));
  slice(row, "1234567890123456789äöå", 20, 20);
  assert(!strcmp(row, "öå"));
  slice(row, "Hyvä🌲!", 0, 20);
  assert(!strcmp(row, "Hyvä?!"));
  slice(row, "\xc3", 0, 20);
  assert(!strcmp(row, "?"));
  Editor fi;
  for (int i = 0; i < 4; i++)
    fi.edit(Key::D2, i, 120, true);
  for (int i = 0; i < 4; i++)
    fi.edit(Key::D6, 100 + i, 120, true);
  assert(!strcmp(fi.text(), "äö") && fi.length() == 4);
  fi.edit(Key::Left, 200);
  fi.edit(Key::Del, 220);
  assert(!strcmp(fi.text(), "ö") && fi.cursor() == 0);
  fi.edit(Key::Hash, 230);
  for (int i = 0; i < 5; i++)
    fi.edit(Key::D2, 300 + i, 120, true);
  assert(!strcmp(fi.text(), "Åö"));
  fi.edit(Key::Right, 400);
  assert(fi.cursor() == 4);
  View localized;
  localized.finnish = true;
  localized.compose(fi, "Test", 120);
  assert(!strcmp(localized.rows[1], "Åö_"));
  Alerts alerts;
  assert(alerts.valid() && alerts.mask("walk") == Alerts::Message);
  assert(alerts.set("walk", 0) && !alerts.mask("walk"));
  assert(alerts.mask("bike") == Alerts::Message);
  assert(alerts.set("bike", Alerts::NewNode) && alerts.mask("bike") == 2);
  assert(alerts.set("walk", 3) && alerts.mask("walk") == 3);
  assert(!alerts.set("too-long-for-a-tag", 2) && !alerts.set("bike", 4));
  assert(alerts.set("walk", 1) && alerts.mask("walk") == 1);
  Visits visits;
  uint8_t one[] = {1, 4, 'w', 'a', 'l', 'k'};
  uint8_t two[] = {2, 4, 'w', 'a', 'l', 'k', 4, 'b', 'i', 'k', 'e'};
  assert(!visits.observe(one, sizeof(one), alerts));
  assert(!visits.observe(two, sizeof(two) - 1, alerts));
  assert(visits.observe(two, sizeof(two), alerts));
  assert(!visits.observe(two, sizeof(two), alerts));
  Chime chime;
  assert(!chime.allowed(false, 0xffffff00));
  assert(chime.allowed(true, 0xffffff00));
  assert(!chime.allowed(true, 200));
  assert(chime.allowed(true, 3000));
  Reasons why;
  why.rows[0].kind = Reasons::Spam;
  why.rows[1].kind = Reasons::Other;
  memcpy(why.rows[1].note, "remember", 9);
  why.erase(0, 2);
  assert(why.rows[0].kind == Reasons::Other &&
         !strcmp(why.rows[0].note, "remember"));
  assert(!why.rows[1].note[0] && why.valid());
  why.rows[0].kind = 255;
  assert(!why.valid());
  PanelGate gate;
  assert(!gate.sample(0, false, false));
  assert(!gate.sample(900, false, false));
  gate.frame(true);
  assert(!gate.sample(1000, true, false));
  assert(!gate.sample(1100, false, true));
  assert(!gate.sample(1200, false, false));
  assert(!gate.sample(1250, false, false));
  assert(gate.sample(1260, true, false));
  gate.frame(false);
  assert(!gate.sample(1300, true, false));
  gate.frame(true);
  assert(!gate.sample(0xfffffff0, false, false));
  assert(!gate.sample(40, false, false));
  assert(gate.sample(50, false, true));
  gate.reset();
  assert(!gate.sample(60, false, true));
  ScreenTimer screen;
  assert(screen.update(59999, Key::None) == ScreenTimer::Idle);
  assert(screen.update(60000, Key::None) == ScreenTimer::Sleep);
  assert(screen.update(70000, Key::Ok) == ScreenTimer::Wake);
  assert(screen.update(71000, Key::Ok) == ScreenTimer::Dispatch);
  assert(screen.update(0xfffffff0, Key::Del) == ScreenTimer::Dispatch);
  assert(screen.update(20, Key::None) == ScreenTimer::Idle);
  assert(screen.update(60000, Key::None) == ScreenTimer::Sleep);
  RecentPackets recent;
  uint8_t packetId[16]{};
  assert(recent.remember(packetId) && !recent.remember(packetId));
  packetId[15] = 1;
  assert(recent.remember(packetId));
  {
    Inbox<5> messages;
    Threads<5> chats;
    uint8_t a[32] = {1}, b[32] = {1};
    b[31] = 2;
    assert(!chats.refresh(messages));
    auto &channel = messages.push();
    memcpy(channel.tag, "DM", 3);
    assert(!chats.refresh(messages));
    auto &old = messages.push();
    messages.bindDirect(old, a, "trail");
    old.unread = true;
    assert(chats.refresh(messages) && chats.count == 1 && chats.unread == 1);
    auto &other = messages.push();
    messages.bindDirect(other, b, "trail");
    assert(chats.refresh(messages) && chats.count == 2 && chats.choice == 1);
    assert(chats.position() == 1);
    auto &fresh = messages.push();
    messages.bindDirect(fresh, a, "ski");
    assert(!strcmp(fresh.tag, "trail"));
    assert(chats.refresh(messages, Key::None, true) && chats.cursor == 1 &&
           chats.position() == 2);
    assert(chats.refresh(messages, Key::Up, true) && chats.position() == 0 &&
           chats.length == 2);
    assert(chats.refresh(messages, Key::Down) && chats.position() == 1 &&
           chats.length == 1);
    assert(chats.refresh(messages, Key::Up) && chats.unread == 1 && old.unread);
    assert(chats.refresh(messages, Key::Down, true) && chats.position() == 2);
    messages.push();
    messages.push();
    messages.push();
    assert(!chats.refresh(messages, Key::None, true));
    chats.reset();
    assert(chats.refresh(messages) && chats.length == 1);
    messages.push();
    messages.push();
    assert(!chats.refresh(messages));
  }
  {
    Inbox<6> box;
    TagHistory view;
    assert(view.refresh(box, "trail") && !view.length);
    auto push = [&](const char *tag, bool unread) -> Message & {
      auto &m = box.push();
      memcpy(m.tag, tag, strlen(tag) + 1);
      m.unread = unread;
      return m;
    };
    auto &old = push("trail", true);
    push("trails", true);
    uint8_t key[32] = {7};
    auto &dm = box.push();
    box.bindDirect(dm, key, "trail");
    dm.unread = true;
    push("trail", true);
    assert(view.refresh(box, "trail") && view.cursor == 1 && view.length == 2 &&
           view.position == 3);
    assert(TagHistory::unread(box, "trail") == 2 &&
           TagHistory::unread(box, "trails") == 1);
    old.unread = false;
    push("trail", true);
    push("DM", true);
    assert(view.refresh(box, "trail") && view.position == 5 &&
           view.cursor == 2);
    assert(TagHistory::unread(box, "trail") == 2 &&
           TagHistory::unread(box, "DM") == 1);
    assert(!view.refresh(box, "trails"));
    assert(view.refresh(box, "trail", Key::Up) && view.position == 2);
    assert(view.refresh(box, "trail", Key::Down) && view.position == 5);
    push("ski", false);
    assert(!view.refresh(box, "trail"));
    view.reset();
    assert(view.refresh(box, "ski") && view.position == 0 && view.length == 1);
    view.reset();
    assert(view.refresh(box, "trail") && view.position == 3);
    assert(dm.unread);
  }
  {
    HeardNodes<32> nodes;
    uint8_t id[8]{}, key[32]{};
    for (unsigned i = 0; i < 32; i++) {
      id[7] = key[31] = i;
      auto &node = nodes.hear(key, id);
      node.avatar = 42;
      node.tag[0] = 'a';
      node.visits.tags[0][0] = 'b';
    }
    assert(nodes.count == 32 && nodes.lookup(id));
    id[7] = key[31] = 0;
    assert(nodes.hear(key, id).avatar == 42);
    id[7] = key[31] = 32;
    auto &fresh = nodes.hear(key, id, 1);
    assert(nodes.count == 32 && fresh.avatar == 0 && !fresh.tag[0] &&
           !fresh.visits.tags[0][0] && fresh.hops == 255);
    id[7] = 2;
    assert(!nodes.lookup(id));
    id[7] = 1;
    assert(nodes.lookup(id));
    for (unsigned i = 33; i < 200; i++) {
      id[7] = key[31] = i;
      nodes.hear(key, id, 1);
    }
    assert(nodes[1].key[31] == 1 && nodes.lookup(id));
    key[31] = 201;
    nodes.hear(key, id, 1);
    assert(!nodes.lookup(id));
    id[7] = 1;
    assert(nodes.lookup(id));
  }
  {
    Inbox<3> visible;
    uint8_t sender[8] = {5};
    auto &first = visible.push();
    memcpy(first.node, sender, 8);
    first.unread = true;
    auto &own = visible.push();
    memcpy(own.node, sender, 8);
    own.privateChat = true;
    own.ack = 88;
    own.state = Message::Pending;
    auto &third = visible.push();
    third.node[0] = 9;
    third.unread = true;
    visible.hideReceived(sender, true);
    assert(visible.size == 2 && visible.unread() == 1 &&
           visible.newest(1).ack == 88);
    assert(visible.acknowledge(88) && own.state == Message::Delivered);
    visible.hideReceived(sender, false);
    assert(visible.size == 3 && visible.unread() == 1 &&
           visible.newest(2).node[0] == 5);
    visible.hideReceived(sender, true);
    unsigned pos = 1, off = 1;
    visible.incoming(5, true, pos, off);
    assert(pos == 2 && off == 1 && visible.newest(pos).ack == 88);
    visible.hideReceived(sender, false);
    assert(visible.size == 3);
    visible.incoming(6, true, pos, off);
    assert(pos == 2 && off == 0 && visible.newest(pos).node[0] == 9);
  }
  {
    TagNodes<3> filtered;
    HeardNodes<3> records;
    Preferences options;
    Alerts events;
    uint8_t a[32] = {10}, b[32] = {11}, c[32] = {12}, d[32] = {13};
    uint8_t idA[8] = {1}, idB[8] = {2}, idC[8] = {3}, idD[8] = {4};
    const uint8_t trail[] = {1, 5, 't', 'r', 'a', 'i', 'l'};
    const uint8_t both[] = {2, 3, 's', 'k', 'i', 5, 't', 'r', 'a', 'i', 'l'};
    records.hear(a, idA).visits.observe(trail, sizeof(trail), events);
    records.hear(b, idB).visits.observe(both, sizeof(both), events);
    records.hear(c, idC);
    assert(filtered.refresh(records, options, "ski") && filtered.count == 1 &&
           filtered.slot == 1);
    assert(filtered.refresh(records, options, "trail") && filtered.count == 2 &&
           filtered.slot == 1);
    records.hear(d, idD, filtered.slot)
        .visits.observe(both, sizeof(both), events);
    assert(filtered.refresh(records, options, "ski") && filtered.count == 2 &&
           filtered.slot == 1);
    assert(filtered.refresh(records, options, "ski", Key::Down) &&
           filtered.slot == 0);
    options.toggleIgnore(idD);
    assert(!filtered.refresh(records, options, "ski", Key::Ok));
    assert(filtered.refresh(records, options, "ski") && filtered.slot == 1 &&
           filtered.count == 1);
    assert(!filtered.refresh(records, options, "unrelated") && !filtered.count);
  }
  Inbox<2> history;
  unsigned position = 0, offset = 0;
  history.incoming(100, false, position, offset);
  assert(history.unread() == 1);
  history.newest(0).unread = false;
  offset = 60;
  history.incoming(101, true, position, offset);
  assert(position == 1 && offset == 60 &&
         history.newest(position).timestamp == 100);
  history.incoming(102, true, position, offset);
  assert(position == 1 && offset == 0 && history.unread() == 2);
  history.push();
  assert(history.unread() == 1);
  Inbox<2> pending;
  uint8_t recipientA[32] = {1}, recipientB[32] = {2};
  for (unsigned i = 0; i < 2; ++i) {
    auto &msg = pending.push();
    msg.bindPeer(i ? recipientB : recipientA, nullptr);
    msg.ack = 72;
    msg.state = Message::Pending;
  }
  assert(!pending.acknowledge(72));
  assert(pending.newest(0).state == Message::Pending &&
         pending.newest(1).state == Message::Pending);
  pending.newest(0).ack = 73;
  assert(!memcmp(pending.acknowledge(72), recipientA, 32));
  assert(!pending.acknowledge(72));
  assert(!memcmp(pending.acknowledge(73), recipientB, 32));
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
