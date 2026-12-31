#include "Handheld.cpp"

namespace handheld {
static MyMesh device;
static void press(Key k = Key::None, unsigned elapsed = 100) {
  nowMs += elapsed;
  panel.next = k;
  tick(device, connected);
}
static void navigate(unsigned item) {
  assert(page == Page::Home);
  for (unsigned i = 0; i < HomeMenu::count && home.position() != item; ++i)
    press(Key::Down);
  assert(home.position() == item);
  press(Key::Ok);
}
static void run() {
  uint8_t testSeed[32] = {1};
  assert(codec.set_material(testSeed, 1));
  device.self_id.pub_key[0] = 45;
  press();
  assert(page == Page::Home && !discovery);
  // The bootloader owns branding. The first application tick must paint Home.
  assert(strstr(panel.rows[0], "MioHere T9") && strstr(panel.rows[1], "Tag channels"));
  // No navigation route may strand a user or send anything on Back.
  for (unsigned i = unsigned(Page::Avatar); i <= unsigned(Page::Settings); ++i) {
    for (Key back : {Key::Back, Key::HoldDel}) {
      go(Page(i));
      for (unsigned step = 0; page != Page::Home && step < 8; ++step)
        key(page == Page::CheckKeys ? Key::HoldDel : back, nowMs);
      assert(page == Page::Home && device.count == 0);
    }
  }

  press(Key::D3);
  assert(!discovery && !device.count && page == Page::Home);
  press(Key::Down);
  press(Key::Down);
  assert(home.entry().page == Page::Withdraw && !device.count);
  press(Key::D4);
  assert(!finnish && home.entry().page == Page::Device);
  press(Key::Left);
  press(Key::Left);
  assert(home.entry().page == Page::Nodes);
  press(Key::Back);
  assert(home.entry().page == Page::Tags);
  char report[256]{};
  assert(!keyboardStatus(report, 12));
  assert(keyboardStatus(report, sizeof(report)));
  puts(report);
  navigate(15);
  assert(page == Page::CheckKeys);
  for (unsigned i = 1; i <= KeyCheck::total; i++)
    press(Key(i));
  assert(keyboardStatus(report, sizeof(report)));
  puts(report);
  press(Key::HoldDel);
  assert(keyboardStatus(report, sizeof(report)));
  puts(report);
  navigate(0);
  assert(page == Page::Tags);
  press(Key::Ok);
  assert(page == Page::Add);
  press(Key::D2);
  press(Key::D3);
  press(Key::Ok);
  assert(page == Page::Channel && !strcmp(active, "ad"));
  press(Key::Back);
  assert(page == Page::TagReader && !history.length);
  press(Key::Hash);
  assert(page == Page::ChannelNodes && !channelNodes.count);
  press(Key::Ok);
  assert(page == Page::ChannelNodes && !device.dm);
  press(Key::Back);
  press(Key::Ok);
  assert(page == Page::Channel);
  press(Key::D4);
  press(Key::D6);
  assert(!strcmp(editor.text(), "gm"));
  authorized = false;
  press(Key::Ok);
  assert(page == Page::Channel && !device.count && editor.length() == 2);
  authorized = true;
  press(Key::Up);
  assert(page == Page::Emoji);
  press(Key::D7);
  press(Key::Ok);
  assert(emojiAt(editor.text() + 2) == 7);
  press(Key::Ok);
  assert(page == Page::TagReader && device.count == 1 && inbox.size == 1);
  ihere::security::PrivateTagName tag{};
  memcpy(tag.text, "ad", 3);
  ihere::security::PrivateTagDecoded decoded;
  assert(codec.decode(device.frames[0], device.lengths[0], &tag, 1,
                      rtc_clock.getCurrentTime(), decoded));
  assert(!strcmp(decoded.channel.text, "ad"));
  assert(!memcmp(decoded.local_payload.data() + 39, inbox.newest(0).body,
                 decoded.local_payload[17]));
  receive(1, decoded.local_payload.data(), decoded.size, 2,
          decoded.packet_id.data(), decoded.sent_at);
  assert(inbox.size == 1);
  press(Key::Back);
  assert(page == Page::Tags && choice == 1);
  InternalFS.fail = true;
  press(Key::Star);
  assert(!prefs.shares("ad"));
  InternalFS.fail = false;
  press(Key::Star);
  assert(prefs.shares("ad"));
  press(Key::Back);
  navigate(8);
  assert(discovery && device.count == 3 && page == Page::Home);
  for (unsigned i = 1; i < 3; ++i) {
    assert(codec.decode(device.frames[i], device.lengths[i], &tag, 1,
                        rtc_clock.getCurrentTime(), decoded));
    assert(decoded.local_payload[3] == (i == 1 ? 1 : 6));
  }
  connected = true;
  press();
  assert(!discovery);
  connected = false;
  press();
  assert(!discovery);
  uint8_t remote[32] = {91}, other[32] = {92};
  uint8_t remoteId[8];
  digest(remote, remoteId);
  unsigned seq = 0;
  auto deliver = [&](const uint8_t *from, const char *text) {
    uint8_t local[138]{}, wire[165]{}, prefix[8] = {88};
    size_t n = 0;
    header(local, text ? 2 : 6);
    local[12] = ++seq;
    digest(from, local + 4);
    if (text) {
      assert(strlen(text) <= 120);
      local[17] = strlen(text);
      memcpy(local + 18, text, local[17]);
    } else {
      memcpy(local + 16, from, 32);
      local[48] = 7;
      local[50] = 1;
      local[51] = 2;
      memcpy(local + 52, "ad", 2);
    }
    assert(codec.encode(local, text ? 18 + strlen(text) : 54,
                        text ? "ad" : nullptr, rtc_clock.getCurrentTime(),
                        prefix, wire, sizeof(wire), n));
    assert(codec.decode(wire, n, &tag, 1, rtc_clock.getCurrentTime(), decoded));
    for (int copy = 0; copy < 2; copy++)
      receive(text ? 1 : 0, decoded.local_payload.data(), decoded.size, 3,
              decoded.packet_id.data(), decoded.sent_at);
  };
  deliver(remote, nullptr);
  navigate(0);
  press(Key::Down);
  press(Key::Ok);
  press(Key::Hash);
  assert(page == Page::ChannelNodes && channelNodes.count == 1);
  press(Key::Right);
  assert(page == Page::PublicKey && !memcmp(recipient.key, remote, 32));
  press(Key::Back);
  press(Key::Ok);
  assert(page == Page::Direct && !memcmp(recipient.key, remote, 32) &&
         !strcmp(recipient.tag, "ad"));
  press(Key::Back);
  press(Key::Back);
  press(Key::Back);
  press(Key::Back);
  assert(page == Page::Home);
  deliver(remote, "first");
  assert(inbox.size == 2 && inbox.unread() == 1 && peers.count == 1);
  navigate(0);
  press(Key::Down);
  press(Key::Ok);
  assert(page == Page::TagReader && !inbox.unread());
  press(Key::Star);
  assert(page == Page::Sender && senderKnown);
  assert(!memcmp(recipient.key, remote, 32) && recipient.hops == 3 &&
         recipient.avatar == 7);
  deliver(other, nullptr);
  deliver(other, "second");
  press(Key::Hash);
  press(Key::Ok);
  assert(page == Page::ReportConsent);
  connected = true;
  press(Key::Ok);
  assert(page == Page::ReportWait);
  uint8_t reply[133]{};
  assert(takeReport(reply, sizeof(reply)) == 18);
  assert(!memcmp(reply, remoteId, 8) && !memcmp(reply + 13, "first", 5));
  assert(!takeReport(reply, sizeof(reply)));
  connected = false;
  press();
  press(Key::Left);
  press(Key::D2);
  press(Key::Ok);
  assert(page == Page::Sender &&
         !strcmp(localRecord.contacts.name(remote), "a"));
  press(Key::Ok);
  assert(page == Page::Direct);
  for (unsigned i = 0; i < 156; ++i)
    press(i % 2 ? Key::D5 : Key::D6);
  assert(editor.length() == 156);
  press(Key::Up);
  press(Key::D7);
  press(Key::Ok);
  assert(editor.length() == 160);
  press(Key::D3);
  assert(editor.length() == 160);
  press(Key::Ok);
  assert(strlen(inbox.newest(0).body) == 160);
  assert(page == Page::Thread && device.dm == 1 &&
         inbox.newest(0).state == Message::Pending);
  assert(!memcmp(device.peer.id.pub_key, remote, 32));
  assert(ack(42) && inbox.newest(0).state == Message::Delivered);
  direct(other, "unrelated");
  press();
  assert(!memcmp(inbox.newest(index).peer, remote, 32));
  press(Key::Back);
  press(Key::Back);
  navigate(4);
  assert(page == Page::Nodes);
  press(Key::Del);
  assert(page == Page::Reason);
  press(Key::Down);
  press(Key::Ok);
  assert(page == Page::Ignored && prefs.ignores(remoteId));
  for (unsigned i = 0; i < inbox.size; ++i) {
    auto &message = inbox.newest(i);
    assert(message.state != Message::Received ||
           memcmp(message.node, remoteId, 8));
  }
  press(Key::Left);
  assert(page == Page::Reason && choice == Reasons::Spam);
  press(Key::Up);
  press(Key::Up);
  press(Key::Ok);
  assert(page == Page::CustomReason);
  press(Key::D0);
  press(Key::Ok);
  assert(page == Page::CustomReason);
  press(Key::Del);
  press(Key::D5);
  InternalFS.fail = true;
  press(Key::Ok);
  assert(page == Page::CustomReason &&
         localRecord.reasons.rows[0].kind == Reasons::Spam);
  InternalFS.fail = false;
  press(Key::Ok);
  assert(page == Page::Ignored &&
         !strcmp(localRecord.reasons.rows[0].note, "j"));
  press(Key::Left);
  press(Key::Ok);
  assert(page == Page::CustomReason && !strcmp(editor.text(), "j"));
  press(Key::Back);
  press(Key::Back);
  assert(page == Page::Ignored);
  auto retained = inbox.size;
  deliver(remote, "ignored");
  direct(remote, "ignored");
  assert(inbox.size == retained);
  press(Key::Ok);
  press(Key::Ok);
  assert(!prefs.ignores(remoteId) && inbox.size == retained + 1);
  press(Key::Back);
  navigate(13);
  press(Key::Ok);
  press(Key::Left);
  press(Key::Ok);
  device.config.hops = 5;
  press(Key::Ok);
  assert(device.config.hops == 5 && !strcmp(panel.rows[0], "Routing changed"));
  press(Key::Ok);
  press(Key::Right);
  press(Key::Ok);
  press(Key::Ok);
  assert(device.config.hops == 6 && store.prefs.hops == 6);
  press(Key::Back);
  assert(page == Page::Home);
  press(Key::None, 60001);
  assert(panel.sleeping);
  press(Key::Ok);
  assert(!panel.sleeping && page == Page::Home);
  navigate(0);
  press(Key::Down);
  press(Key::Ok);
  press(Key::Ok);
  press(Key::D7);
  assert(editor.length() == 1);
  panel.ok = false;
  dirty = true;
  press();
  assert(page == Page::Home && editor.length() == 0);
  panel.ok = true;
  press();
  // Complete a keyboard-only workflow without calling go() or setting page.
  for (unsigned item = 0; item < HomeMenu::count; ++item) {
    navigate(item);
    const auto &entry = HomeMenu::groups[item / 4].items[item % 4];
    assert(page == entry.page);
    if (item == 8) {
      assert(discovery);
      press(Key::Ok);
      assert(!discovery);
    }
    if (item == 14) {
      assert(finnish);
      press(Key::Ok);
      assert(!finnish);
    }
    if (page != Page::Home)
      press(Key::HoldDel);
    assert(page == Page::Home && home.position() == item);
  }
  char longText[121];
  memset(longText, 'x', 120);
  longText[120] = 0;
  deliver(remote, longText);
  navigate(0);
  press(Key::Down);
  press(Key::Ok);
  for (unsigned i = 0;
       i < inbox.size && inbox.newest(history.position).body[0] != 'x'; i++)
    press(Key::Up);
  assert(page == Page::TagReader && inbox.newest(history.position).unread);
  press(Key::Right);
  assert(pageOffset == 1 && !inbox.newest(history.position).unread);
  press(Key::Hash);
  assert(page == Page::ChannelNodes && channelNodes.count == 2);
  press(Key::Down);
  press(Key::Ok);
  assert(page == Page::Direct && !memcmp(recipient.key, other, 32));
  press(Key::Back);
  press(Key::Back);
  assert(page == Page::TagReader && pageOffset == 1 &&
         inbox.newest(history.position).body[0] == 'x');
  press(Key::Back);
  assert(page == Page::Tags && choice == 1);
  press(Key::Back);
  navigate(1);
  assert(page == Page::Inbox && !inbox.newest(index).privateChat);
  press(Key::Right);
  assert(pageOffset == 1 && strstr(panel.rows[0], "#Nodes"));
  const auto savedSerial = inbox.newest(index).serial;
  press(Key::Hash);
  assert(page == Page::ChannelNodes && channelNodes.count == 2);
  const auto savedSlot = channelNodes.slot;
  deliver(other, "arrived later");
  press();
  assert(channelNodes.slot == savedSlot);
  press(Key::Back);
  assert(page == Page::Inbox && inbox.newest(index).serial == savedSerial &&
         pageOffset == 1);
  press(Key::Back);
  navigate(0);
  press(Key::Down);
  press(Key::Del);
  assert(page == Page::Remove);
  press(Key::Back);
  assert(page == Page::Tags && choice == 1 && prefs.shares("ad"));
  press(Key::Back);
  navigate(8);
  assert(discovery);
  navigate(0);
  press(Key::Down);
  press(Key::Right);
  press(Key::Ok);
  assert(page == Page::AreaSetup && choice == 1);
  unsigned before = device.count;
  press(Key::Ok);
  assert(gps.fix.state == AreaFix::Seeking);
  press(Key::Back);
  assert(page == Page::Heat && gps.fix.state == AreaFix::Idle &&
         before == device.count);
  press(Key::Ok);
  press(Key::Ok);
  assert(page == Page::AreaWait);
  connected = true;
  press();
  assert(page == Page::AreaSetup && gps.fix.state == AreaFix::Idle &&
         !discovery);
  connected = false;
  press();
  press(Key::Back);
  press(Key::Back);
  assert(page == Page::Tags && choice == 1);
  press(Key::Left);
  assert(page == Page::TagAlerts);
  // Model a phone moving the channel while its alert page is open.
  connected = true;
  press();
  ChannelDetails moved = device.channels[1];
  assert(commitChannel(device, 2, moved));
  ChannelDetails replacement = moved;
  memcpy(replacement.name, "#miohere-tag-other", 19);
  assert(commitChannel(device, 1, replacement));
  press(Key::Back);
  assert(page == Page::Tags && choice == 2 && !strcmp(displayedTag, "ad"));
  assert(!prefs.shares("ad"));
  // A slot change before the next paint cannot redirect a delete.
  assert(commitChannel(device, 2, ChannelDetails{}));
  press(Key::Del);
  assert(page == Page::Tags && !choice);
  assert(commitChannel(device, 1, moved));
  connected = false;
  press();
  press(Key::Down);
  press(Key::Star);
  assert(prefs.shares("ad"));
  press(Key::Del);
  store.channels.fail = true;
  press(Key::Ok);
  assert(page == Page::Remove && !prefs.shares("ad") &&
         findChannel("#miohere-tag-ad", false) == 1);
  store.channels.fail = false;
  press(Key::Ok);
  assert(page == Page::Tags && findChannel("#miohere-tag-ad", false) < 0);
  puts("Controller passed: Tag editor, authorization, V2 receive, echo "
       "suppression, discovery, report, contacts, private ACK, ignore, "
       "routing, sleep, display loss, menus, long messages, GPS cancellation "
       "and channel rollback.");
}
} // namespace handheld
int main() { handheld::run(); }
