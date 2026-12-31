#include "AreaReceiver.h"
#include "BusinessMenu.h"
#include "DirectKeys.h"
#include "Discovery.h"
#include "HeardNodes.h"
#include "Heatmap.h"
#include "HomeMenu.h"
#include "KeyboardHooks.h"
#include "LocalStore.h"
#include "MioHereBusinessSettings.h"
#include "MioHereIssuance.h"
#include "MioHerePrivateTag.h"
#include "MioHereTagChannel.h"
#include "MyMesh.h"
#include "Panel.h"
#include "Preferences.h"
#include "RadioStatus.h"
#include "ReportSelection.h"
#include "T9Catalog.h"
#include "TagHistory.h"
#include "TagNodes.h"
#include "Threads.h"
#include "Ui.h"
#include "target.h"
#include <SHA256.h>

extern DataStore store;
namespace handheld {
static uint8_t savePublisher(const uint8_t *, size_t, bool);
namespace {
bool endorsed(const Feeds::Source &source) {
  if (!catalogCount || !miohere_issuance_ready())
    return false;
  const auto now = rtc_clock.getCurrentTime();
  for (unsigned i = 0; i < catalogCount; i++)
    if (catalog[i].endorses(source.grant, source.key, now))
      return true;
  return false;
}
Panel panel;
KeyCheck keyCheck;
MyMesh *mesh;

Inbox<24> inbox;
Threads<24> chats;
TagHistory history;
RecentPackets recent;
Observations<64> nearby;
Editor editor;
Preferences prefs;
Feeds feeds;
BulletinCursor bulletin;
Heatmap heat;
MapSheet sheet;
int mapLeft = 68, mapTop = 108;
bool overlay = false;
AreaReceiver gps;
bool previewShown = false;
constexpr unsigned zooms[] = {1, 5, 10, 20};
LocalRecord localRecord;
bool storeReady = false, finnish = false;
Chime chime;
const char *const reasons[] = {"Unspecified", "Spam", "Abuse", "Excess traffic",
                               "Write a reason"};
void notifyLocal(bool enabled) {
  if (storeReady && chime.allowed(enabled, elapsedMs()))
    board.notifyMessage();
}
const char *tr(const char *text) { return translate(finnish, text); }
constexpr char feedName[] = "#miohere-announcements";
BusinessMenu advanced;
HomeMenu home;
Page page = Page::Home;
unsigned choice, index, pageOffset;
uint32_t refreshAt, nextAdvert, startupAt;
bool showingStartup = false;
bool discovery, companionConnected, dirty = true;
char displayedTag[17]{};
ScreenTimer screenTimer;
char active[17]{}, status[rowBytes]{};
AvatarPicker picker;
Page composePage = Page::Channel;
Page peerOrigin = Page::Nodes;
unsigned peerChoice;
HeardNodes<32> peers;
TagNodes<32> channelNodes;
Page channelOrigin = Page::TagReader;
unsigned channelOffset = 0;
uint32_t channelSerial = 0;
Peer recipient{};
Page senderOrigin = Page::Inbox;
uint32_t senderSerial, reportEpoch;
ReportSelection handoff;
bool canTransfer() {
  const Link link = readLink();
  return companionConnected && link.connected && link.owner && link.storage &&
         reportEpoch == linkGeneration() && miohere_issuance_ready();
}
unsigned senderOffset;
bool senderKnown = false;
unsigned pinnedPeer() {
  if (page == Page::ChannelNodes ||
      (peerOrigin == Page::ChannelNodes &&
       (page == Page::PublicKey || page == Page::Direct ||
        page == Page::EditLabel || page == Page::Reason ||
        page == Page::CustomReason ||
        (page == Page::Emoji && composePage == Page::Direct))))
    return channelNodes.slot;
  if (page == Page::Nodes)
    return choice;
  if (peerOrigin == Page::Nodes &&
      (page == Page::PublicKey || page == Page::Direct ||
       page == Page::EditLabel || page == Page::Reason ||
       page == Page::CustomReason ||
       (page == Page::Emoji && composePage == Page::Direct)))
    return peerChoice;
  return 32;
}

#include "RadioActions.inc"
void show(const char *msg) {
  snprintf(status, sizeof(status), "%s", tr(msg));
  dirty = true;
}
void go(Page dest) {
  page = dest;
  choice = index = pageOffset = 0;
  show("");
}
bool persist() {
  if (storeReady && localRecord.save(prefs, feeds, finnish))
    return true;
  show("Storage error");
  return false;
}
} // namespace
bool commitChannel(MyMesh &radio, int slot, const ChannelDetails &next) {
  using namespace Adafruit_LittleFS_Namespace;
  auto *fs = store.getSecondaryFS();
  if (!fs)
    return false;
  ChannelDetails old{};
  if (!radio.getChannel(slot, old) || !memchr(old.name, 0, sizeof(old.name)) ||
      !memchr(next.name, 0, sizeof(next.name)))
    return false;
  // A withdrawn selection stays withdrawn if the channel write fails.
  // The same rule applies when the paired phone replaces a slot.
  if (strcmp(old.name, next.name)) {
    const char *tag = miohere::localTag(old.name);
    if (tag && prefs.shares(tag)) {
      if (!prefs.commitShare(tag, persist)) {
        discovery = false;
        return false;
      }
      nextAdvert = elapsedMs();
    }
  }
  return updateSlot<MAX_GROUP_CHANNELS>(
      radio, slot, next, [&](size_t bytes, auto source) {
        return writeChecked(*fs, "/t9ch.tmp", "/channels2", FILE_O_READ,
                            FILE_O_WRITE, bytes, source);
      });
}
namespace {
void block(unsigned kind, const char *note) {
  if (prefs.ignores(recipient.id)) {
    if (peerOrigin == Page::Ignored && peerChoice < prefs.blockedCount &&
        !memcmp(prefs.blocked[peerChoice], recipient.id, 8)) {
      auto &detail = localRecord.reasons.rows[peerChoice];
      auto previous = detail;
      detail = Reasons::Detail{};
      detail.kind = kind;
      snprintf(detail.note, sizeof(detail.note), "%s", note);
      if (!persist()) {
        detail = previous;
        return;
      }
      editor.clear();
      go(Page::Ignored);
      choice = peerChoice;
      show("Reason saved");
      return;
    }
    go(Page::Ignored);
    return;
  }
  unsigned at = prefs.blockedCount;
  if (!prefs.toggleIgnore(recipient.id)) {
    show("Ignore list full");
    return;
  }
  auto &detail = localRecord.reasons.rows[at];
  detail.kind = kind;
  snprintf(detail.note, sizeof(detail.note), "%s", note);
  if (!persist()) {
    prefs.toggleIgnore(recipient.id);
    detail = Reasons::Detail{};
    return;
  }
  inbox.hideReceived(recipient.id, true);
  heat.forget(recipient.id);
  nearby.forget(recipient.id);
  editor.clear();
  go(Page::Ignored);
  choice = at;
  show("Ignored locally");
}
void unblock(unsigned at) {
  if (at >= prefs.blockedCount)
    return;
  const unsigned last = prefs.blockedCount - 1;
  auto original = localRecord.reasons.rows[at];
  uint8_t id[8];
  memcpy(id, prefs.blocked[at], 8);
  localRecord.reasons.erase(at, prefs.blockedCount);
  prefs.toggleIgnore(id);
  if (!persist()) {
    if (last != at)
      memcpy(prefs.blocked[last], prefs.blocked[at], 8);
    memcpy(prefs.blocked[at], id, 8);
    ++prefs.blockedCount;
    localRecord.reasons.rows[last] = localRecord.reasons.rows[at];
    localRecord.reasons.rows[at] = original;
    return;
  }
  inbox.hideReceived(id, false);
  go(Page::Ignored);
  show("Ignore removed");
}
constexpr unsigned messageLimit(Page p) {
  return p == Page::Direct ? Editor::directBytes : Editor::channelBytes;
}
void send(bool dm) {
  if (editor.length() > messageLimit(dm ? Page::Direct : Page::Channel)) {
    show("Message full");
    return;
  }
  if (!editor.length())
    return;
  if (dm && prefs.ignores(recipient.id)) {
    show("Unignore first");
    return;
  }
  if (!miohere_issuance_ready()) {
    show("Check auth / time");
    return;
  }
  uint32_t expected = 0, timeout = 0;
  if (dm) {
    auto contact = mesh->lookupContactByPubKey(recipient.key, 32);
    if (!contact) {
      ContactInfo entry{};
      memcpy(entry.id.pub_key, recipient.key, 32);
      entry.type = ADV_TYPE_CHAT;
      entry.out_path_len = OUT_PATH_UNKNOWN;
      snprintf(entry.name, sizeof(entry.name), "Node %02X%02X", recipient.id[0],
               recipient.id[1]);
      if (mesh->addContact(entry))
        contact = mesh->lookupContactByPubKey(recipient.key, 32);
    }
    if (!contact || !mesh->sendMessage(*contact, rtc_clock.getCurrentTime(), 0,
                                       editor.text(), expected, timeout)) {
      show("Send failed. Retry");
      return;
    }
  } else {
    char name[32];
    snprintf(name, sizeof(name), "#miohere-tag-%s", active);
    uint8_t data[18 + Editor::channelBytes]{};
    header(data, 2);
    data[17] = editor.length();
    memcpy(data + 18, editor.text(), data[17]);
    if (!transmit(name, data, 18 + data[17])) {
      show("Send failed. Retry");
      return;
    }
  }
  auto &m = inbox.push();
  m.timestamp = rtc_clock.getCurrentTime();
  if (dm)
    memcpy(m.node, recipient.id, 8);
  else
    digest(mesh->self_id.pub_key, m.node);
  if (dm)
    inbox.bindDirect(m, recipient.key, recipient.tag);
  else
    strcpy(m.tag, active);
  strcpy(m.body, editor.text());
  m.ack = expected;
  m.deadline = elapsedMs() + timeout;
  m.state = dm && expected ? Message::Pending : Message::Queued;
  editor.clear();
  if (dm) {
    chats.select(m);
    go(Page::Thread);
  } else {
    history.select(m);
    go(Page::TagReader);
  }
}
bool mayLocate() {
  if (!storeReady || companionConnected || !discovery ||
      !prefs.shares(active) || !miohere_issuance_ready())
    return false;
  char name[32];
  snprintf(name, sizeof(name), "#miohere-tag-%s", active);
  return findChannel(name, false) >= 0;
}
void browseChannelNodes(const char *tag, uint32_t serial) {
  if (tag != active)
    strcpy(active, tag);
  channelOffset = pageOffset;
  channelSerial = serial;
  channelOrigin = page;
  channelNodes.reset();
  go(Page::ChannelNodes);
}
void key(Key k, uint32_t now) {
  dirty = true;
  status[0] = 0;
  if (page == Page::CheckKeys) {
    if (k == Key::HoldDel)
      go(Page::Home);
    else
      keyCheck.record(k);
    return;
  }
  if (k == Key::HoldDel)
    k = Key::Back;
  if (k == Key::Back && page != Page::Settings && page != Page::Home) {
    if (page == Page::AreaWait || page == Page::AreaSetup) {
      gps.cancel();
      go(Page::Heat);
      return;
    }
    if (page == Page::EraseMap) {
      page = Page::MapView;
      return;
    }
    if (page == Page::MapView) {
      go(overlay ? Page::Heat : Page::Home);
      return;
    }
    if (page == Page::ReportWait || page == Page::ReportConsent) {
      handoff.cancel();
      go(Page::Sender);
      return;
    }
    if (page == Page::ChannelNodes) {
      go(channelOrigin);
      pageOffset = channelOffset;
      if (channelOrigin == Page::Inbox) {
        for (unsigned i = 0; i < inbox.size; ++i)
          if (inbox.newest(i).serial == channelSerial) {
            index = i;
            return;
          }
        go(Page::Home);
        show("Message expired");
      }
      return;
    }
    if (page == Page::Sender) {
      for (unsigned i = 0; i < inbox.size; i++) {
        if (inbox.newest(i).serial != senderSerial)
          continue;
        page = senderOrigin;
        index = i;
        pageOffset = senderOffset;
        return;
      }
      go(senderOrigin == Page::TagReader ? Page::Tags : Page::Home);
      show("Message expired");
      return;
    }
    if (page == Page::TagReader || page == Page::Remove ||
        page == Page::TagAlerts || page == Page::Heat) {
      go(Page::Tags);
      char names[MAX_GROUP_CHANNELS][17];
      auto n = tags(names);
      for (unsigned i = 0; i < n; ++i)
        if (!strcmp(names[i], active)) {
          choice = i + 1;
          break;
        }
      return;
    }
    if (page == Page::Channel) {
      editor.clear();
      go(Page::TagReader);
      return;
    }
    if (page == Page::Thread) {
      go(Page::Chats);
      return;
    }
    if (page == Page::Emoji) {
      page = composePage;
      return;
    }
    if (page == Page::CustomReason) {
      editor.clear();
      go(Page::Reason);
      return;
    }
    if (page == Page::Reason) {
      go(peerOrigin);
      choice = peerChoice;
      return;
    }
    if (page == Page::Unignore) {
      page = Page::Ignored;
      return;
    }

    if (page == Page::Subscribe) {
      page = Page::Directory;
      return;
    }
    if (page == Page::Directory) {
      go(Page::Feeds);
      return;
    }
    if (page == Page::ImportKey) {
      editor.clear();
      go(Page::Feeds);
      return;
    }
    if (page == Page::FeedKey) {
      page = Page::FeedDetail;
      return;
    }
    if (page == Page::FeedDetail || page == Page::Unfollow) {
      page = Page::Feeds;
      choice = index + 1;
      pageOffset = 0;
      return;
    }
    if (page == Page::PublicKey || page == Page::EditLabel ||
        page == Page::RemoveContact || page == Page::Direct) {
      editor.clear();
      page = peerOrigin;
      choice = peerChoice;
      return;
    }
    if (page == Page::Add)
      editor.clear();
    go(page == Page::Add ? Page::Tags : Page::Home);
    return;
  }
  if (page == Page::Home) {
    if (home.press(k)) {
      const auto &item = home.entry();
      if (item.action == HomeMenu::Action::Language) {
        finnish = !finnish;
        if (persist())
          show("Language saved");
        else {
          finnish = !finnish;
          show("Storage error");
        }
        return;
      }
      if (item.action == HomeMenu::Action::Discovery) {
        if (companionConnected) {
          show("Use App discovery");
          return;
        }
        if (discovery) {
          discovery = false;
          show(announce(Selection{}) ? "Discovery off" : "Off. Recall failed");
          return;
        }
        if (!storeReady) {
          show("Storage error");
          return;
        }
        if (!listening()) {
          show("Check auth / time");
          return;
        }
        if (!selection().bytes[0]) {
          show("Share Tag first");
          return;
        }
        discovery = true;
        nextAdvert = now;
        show("Discovery on");
      } else {
        if (item.page == Page::Settings)
          advanced = BusinessMenu{};
        if (item.page == Page::Avatar)
          picker = {localRecord.avatarId(), false};
        if (item.page == Page::Chats)
          chats.reset();
        if (item.page == Page::MapView)
          overlay = false;
        if (item.page == Page::CheckKeys)
          keyCheck = KeyCheck{};
        go(item.page);
      }
    }
  } else if (page == Page::Emoji) {
    if (k == Key::Ok) {
      if (!picker.id)
        return;
      page = composePage;
      if (!editor.insertEmoji(picker.id, messageLimit(composePage)))
        show("Message full");
    } else
      picker.select(k);
  } else if (page == Page::Avatar) {
    if (k == Key::Ok) {
      unsigned old = localRecord.avatarId();
      localRecord.setAvatar(picker.id);
      if (!persist()) {
        localRecord.setAvatar(old);
        return;
      }
      if (discovery)
        nextAdvert = now;
      go(Page::Home);
      show("Avatar saved");
    } else
      picker.select(k);
  } else if (page == Page::Ignored && prefs.blockedCount) {
    move(choice, prefs.blockedCount, k);
    if (k == Key::Left) {
      peerOrigin = Page::Ignored;
      peerChoice = choice;
      recipient = Peer{};
      memcpy(recipient.id, prefs.blocked[choice], 8);
      go(Page::Reason);
      choice = localRecord.reasons.rows[peerChoice].kind;
      return;
    }
    if (k == Key::Ok || k == Key::Del)
      page = Page::Unignore;
  } else if (page == Page::Unignore && k == Key::Ok) {
    unblock(choice);
  } else if (page == Page::Reason) {
    move(choice, 5, k);
    if (k == Key::Ok) {
      if (choice == Reasons::Other) {
        editor.clear();
        if (peerOrigin == Page::Ignored && peerChoice < prefs.blockedCount)
          editor.load(localRecord.reasons.rows[peerChoice].note);
        go(Page::CustomReason);
      } else
        block(choice, "");
    }
  } else if (page == Page::CustomReason) {
    if (k == Key::Ok) {
      if (editor.length() && strspn(editor.text(), " ") < editor.length())
        block(Reasons::Other, editor.text());
      else
        show("Enter a reason");
    } else
      editor.edit(k, now, 48, finnish);
  } else if (page == Page::AlertsMenu || page == Page::TagAlerts) {
    move(choice, 2, k);
    if (k != Key::Ok)
      return;
    auto &alerts = localRecord.alerts;
    if (page == Page::TagAlerts) {
      uint8_t previous = alerts.mask(active);
      if (!alerts.set(active, previous ^ (1 << choice))) {
        show("Alert list full");
        return;
      }
      if (!persist())
        alerts.set(active, previous);
    } else {
      auto &flag = choice ? alerts.bulletin : alerts.direct;
      flag ^= 1;
      if (!persist())
        flag ^= 1;
    }
  } else if (page == Page::Feeds) {
    move(choice, feeds.count + 1 + (catalogCount ? 1 : 0), k);
    if (choice > feeds.count) {
      if (k == Key::Ok)
        go(Page::Directory);
      return;
    }
    if (k == Key::Ok && !choice) {
      editor.clear();
      go(Page::ImportKey);
    } else if (choice && (k == Key::Ok || k == Key::Del)) {
      index = choice - 1;
      pageOffset = 0;
      bulletin = BulletinCursor{};
      page = k == Key::Del ? Page::Unfollow : Page::FeedDetail;
    }
  } else if (page == Page::Directory && catalogCount) {
    auto &entry = catalog[choice];
    if (k == Key::Up || k == Key::Down) {
      move(choice, catalogCount, k);
      pageOffset = 0;
    } else if (k == Key::Left && pageOffset)
      --pageOffset;
    else if (k == Key::Right &&
             (pageOffset + 1) * 63 < glyphs(entry.description))
      ++pageOffset;
    else if (k == Key::Ok) {
      if (!miohere_issuance_ready()) {
        show("Check auth / time");
        return;
      }
      if (!entry.current(rtc_clock.getCurrentTime())) {
        show("Outside valid dates");
        return;
      }
      page = Page::Subscribe;
    }
  } else if (page == Page::Subscribe && catalogCount && k == Key::Ok) {
    auto &entry = catalog[choice];
    if (!miohere_issuance_ready() ||
        !entry.current(rtc_clock.getCurrentTime())) {
      show("Check auth / time");
      return;
    }
    uint8_t code = savePublisher(entry.data, entry.size, true);
    if (code) {
      show(code == 4                         ? "Check key / capacity"
           : code == 5                       ? "Key conflict"
           : code == 3 && companionConnected ? "Disconnect to add"
                                             : "Not saved");
      return;
    }
    go(Page::Feeds);
    show("Subscribed");
  } else if (page == Page::ImportKey) {
    if (k != Key::Ok) {
      editor.edit(k, now, 64);
      return;
    }
    if (!storeReady || !feeds.add(editor.text())) {
      show("Check key / capacity");
      return;
    }
    if (findChannel(feedName, true) < 0 || !persist()) {
      feeds.remove(feeds.count - 1);
      show("Not saved");
      return;
    }
    editor.clear();
    go(Page::Feeds);
  } else if (page == Page::FeedKey) {
    if (k == Key::Left || k == Key::Ok)
      page = Page::FeedDetail;
  } else if (page == Page::FeedDetail) {
    auto &news = feeds.sources[index].news;
    if (!bulletin.refresh(news)) {
      page = Page::Feeds;
      choice = index + 1;
      show("Message expired");
      return;
    }
    if (k == Key::Ok) {
      page = Page::FeedKey;
      return;
    }
    if (k == Key::Left && pageOffset)
      --pageOffset;
    if (k == Key::Right) {
      if (news.size()) {
        MessageLayout layout(news.at(bulletin.position).text);
        if (layout.mixed && pageOffset + 1 < layout.pages) {
          ++pageOffset;
          return;
        }
      }
      page = Page::FeedKey;
    }
    if (news.size() && (k == Key::Up || k == Key::Down)) {
      unsigned at = bulletin.position;
      move(at, news.size(), k);
      bulletin.select(news, at);
      pageOffset = 0;
    }
  } else if (page == Page::Unfollow && k == Key::Ok) {
    if (!feeds.unsubscribe(index, []() { return persist(); }))
      return;
    go(Page::Feeds);
  } else if (page == Page::Tags) {
    char names[MAX_GROUP_CHANNELS][17];
    auto n = tags(names);
    // A phone may have removed or reordered rows since the last paint.
    if (choice && (choice > n || strcmp(displayedTag, names[choice - 1]))) {
      choice = 0;
      show("Tags changed. Select");
      return;
    }
    move(choice, n + 1, k);
    if (choice && choice <= n && k == Key::Left) {
      strcpy(active, names[choice - 1]);
      go(Page::TagAlerts);
      return;
    }
    if (choice && choice <= n && k == Key::Right) {
      strcpy(active, names[choice - 1]);
      go(Page::Heat);
      return;
    }
    if (choice && choice <= n && k == Key::Star) {
      const char *tag = names[choice - 1];
      if (!prefs.commitShare(tag, persist)) {
        if (!status[0])
          show("Max 4 shared Tags");
        else
          discovery = false;
        return;
      }
      show(prefs.shares(tag) ? "Share if discovery" : "No longer shared");
      nextAdvert = now;
    }
    if (choice && choice <= n && k == Key::Del) {
      strcpy(active, names[choice - 1]);
      go(Page::Remove);
      return;
    }
    if (k == Key::Ok && choice <= n) {
      if (!choice)
        go(Page::Add);
      else {
        strcpy(active, names[choice - 1]);
        history.reset();
        go(Page::TagReader);
      }
    }
  } else if (page == Page::Withdraw && k == Key::Ok) {
    if (companionConnected) {
      show("Disconnect to edit");
      return;
    }
    uint8_t packet[17]{};
    header(packet, 5);
    if (!transmit(discoveryName, packet, sizeof(packet))) {
      show("Send failed. Retry");
      return;
    }
    go(Page::Home);
    show("Withdrawal queued");
  } else if (page == Page::AreaSetup) {
    if (k == Key::Right && choice < 3)
      ++choice;
    if (k == Key::Left && choice)
      --choice;
    if (k != Key::Ok)
      return;
    if (companionConnected) {
      show("Disconnect to edit");
      return;
    }
    if (!discovery) {
      show("Enable discovery");
      return;
    }
    if (!prefs.shares(active)) {
      show("Share Tag first");
      return;
    }
    if (!mayLocate()) {
      show("Check auth / time");
      return;
    }
    previewShown = false;
    gps.begin(choice, now);
    page = Page::AreaWait;
  } else if (page == Page::AreaWait) {
    if (k != Key::Ok || !previewShown || gps.fix.state != AreaFix::Preview)
      return;
    if (!mayLocate()) {
      gps.cancel();
      go(Page::AreaSetup);
      show("Sharing cancelled");
      return;
    }
    uint8_t packet[40]{};
    auto size = gps.fix.encode(packet, active, now);
    if (!size) {
      gps.cancel();
      go(Page::AreaSetup);
      show("Fix expired");
      return;
    }
    header(packet, 5);
    if (!transmit(discoveryName, packet, size)) {
      show("Send failed. Retry");
      return;
    }
    gps.cancel();
    go(Page::Tags);
    show("Area queued");
  } else if (page == Page::EraseMap && k == Key::Ok) {
    sheet.clear();
    go(Page::Home);
    show("Map removed");
  } else if (page == Page::MapView && sheet.loaded()) {
    if (k == Key::Del) {
      page = Page::EraseMap;
      return;
    }
    if ((k == Key::Ok || k == Key::Star) && sheet.count()) {
      choice = k == Key::Ok  ? choice % sheet.count() + 1
               : choice <= 1 ? sheet.count()
                             : choice - 1;
      auto p = sheet.place(choice - 1);
      mapLeft = constrain(int(p[0]) - 60, 0, 136);
      mapTop = constrain(int(p[1]) - 20, 0, 216);
    }
    if (k == Key::Left || k == Key::Right || k == Key::Up || k == Key::Down) {
      choice = 0;
      mapLeft = constrain(mapLeft + (k == Key::Right  ? 32
                                     : k == Key::Left ? -32
                                                      : 0),
                          0, 136);
      mapTop = constrain(mapTop + (k == Key::Down ? 16
                                   : k == Key::Up ? -16
                                                  : 0),
                         0, 216);
    }
  } else if (page == Page::Heat) {
    if (k == Key::Hash && sheet.loaded()) {
      overlay = true;
      go(Page::MapView);
      heat.areas(active, rtc_clock.getCurrentTime(), [](const Area &a) {
        int x, y;
        if (sheet.project(a.latitude(), a.longitude(), x, y)) {
          mapLeft = constrain(x - 60, 0, 136);
          mapTop = constrain(y - 20, 0, 216);
        }
      });
      return;
    }
    if (k == Key::Ok) {
      go(Page::AreaSetup);
      choice = 1;
      return;
    }
    if (k == Key::Right && choice < 3)
      ++choice;
    if (k == Key::Left && choice)
      --choice;
  } else if (page == Page::Remove && k == Key::Ok) {
    char name[32];
    snprintf(name, sizeof(name), "#miohere-tag-%s", active);
    if (companionConnected) {
      show("Disconnect to edit");
      return;
    }
    int slot = findChannel(name, false);
    if (slot < 0) {
      show("Channel changed");
      return;
    }
    if (commitChannel(*mesh, slot, ChannelDetails{}))
      go(Page::Tags);
    else
      show("Storage error");
  } else if (page == Page::Add) {
    if (k != Key::Ok) {
      editor.edit(k, now, 16);
      return;
    }
    if (!ihere::security::PrivateTagProtocol::valid_tag(editor.text())) {
      show("Use a-z 0-9 or dash");
      return;
    }
    char name[32];
    snprintf(name, sizeof(name), "#miohere-tag-%s", editor.text());
    int result = findChannel(discoveryName, true);
    if (result >= 0)
      result = findChannel(name, true);
    if (result < 0) {
      show(result == -2         ? "Storage error"
           : companionConnected ? "Disconnect to add"
                                : "Channel table full");
      return;
    }
    history.reset();
    strcpy(active, editor.text());
    editor.clear();
    go(Page::Channel);
  } else if (page == Page::Channel || page == Page::Direct) {
    if (k == Key::Up) {
      composePage = page;
      picker = {1, false};
      page = Page::Emoji;
      return;
    }
    if (k == Key::Ok)
      send(page == Page::Direct);
    else
      editor.edit(k, now, messageLimit(page), finnish);
  } else if (page == Page::Chats) {
    if (!chats.refresh(inbox, k)) {
      chats.reset();
      return;
    }
    if (k == Key::Ok) {
      go(Page::Thread);
      index = chats.position();
    } else if (k == Key::Right || k == Key::Left) {
      const auto &m = inbox.newest(chats.position());
      peerOrigin = Page::Chats;
      peerChoice = 0;
      recipient = Peer{};
      memcpy(recipient.key, m.peer, 32);
      digest(recipient.key, recipient.id);
      if (k == Key::Right)
        go(Page::PublicKey);
      else {
        const char *old = localRecord.contacts.name(recipient.key);
        editor.load(old ? old : "");
        go(Page::EditLabel);
      }
    }
  } else if ((page == Page::Inbox && inbox.size) || page == Page::Thread ||
             page == Page::TagReader) {
    if (page == Page::TagReader) {
      if (!history.refresh(inbox, active, k)) {
        go(Page::Tags);
        show("Message expired");
        return;
      }
      index = history.position;
      if (k == Key::Hash) {
        browseChannelNodes(active, 0);
        return;
      }
      if (!history.length) {
        if (k == Key::Ok)
          go(Page::Channel);
        return;
      }
    } else if (page == Page::Thread) {
      if (!chats.refresh(inbox, k, true)) {
        chats.reset();
        go(Page::Chats);
        show("Message expired");
        return;
      }
      index = chats.position();
    } else
      move(index, inbox.size, k);
    if (k == Key::Up || k == Key::Down)
      pageOffset = 0;
    const auto &m = inbox.newest(index);
    if (k == Key::Hash && page == Page::Inbox && !m.privateChat) {
      browseChannelNodes(m.tag, m.serial);
      return;
    }
    if (k == Key::Star && !m.privateChat && m.state == Message::Received) {
      senderOrigin = page;
      senderSerial = m.serial;
      senderOffset = pageOffset;
      auto match = peers.lookup(m.node);
      senderKnown = match != nullptr;
      recipient = match ? *match : Peer{};
      recipient.hops = m.hops;
      memcpy(recipient.id, m.node, 8);
      strcpy(recipient.tag, m.tag);
      go(Page::Sender);
      return;
    }
    unsigned pages = conversationPages(m.body);
    if (k == Key::Right && pageOffset + 1 < pages)
      ++pageOffset;
    if (k == Key::Left && pageOffset)
      --pageOffset;
    if (k == Key::Ok) {
      if (!m.privateChat) {
        char target[32];
        snprintf(target, sizeof(target), "#miohere-tag-%s", m.tag);
        if (findChannel(target, false) < 0) {
          show("Channel changed");
          return;
        }
        strcpy(active, m.tag);
        history.select(m);
        go(Page::Channel);
      } else {
        peerOrigin = page;
        peerChoice = choice;
        recipient = Peer{};
        memcpy(recipient.key, m.peer, 32);
        digest(recipient.key, recipient.id);
        strcpy(recipient.tag, m.tag);
        page = Page::Direct;
      }
    }
  } else if (page == Page::EditLabel || page == Page::RemoveContact) {
    auto &book = localRecord.contacts;
    if (k != Key::Ok) {
      if (page == Page::EditLabel)
        editor.edit(k, now, Contacts::limit, finnish);
      return;
    }
    static Contacts original;
    original = book;
    if (page == Page::RemoveContact)
      book.erase(peerChoice);
    else if (!book.put(recipient.key, editor.text())) {
      show(Contacts::validLabel(editor.text()) ? "Contacts full"
                                               : "Enter a label");
      return;
    }

    if (!persist()) {
      book = original;
      return;
    }
    editor.clear();
    go(peerOrigin);
    choice = peerOrigin == Page::ContactsList && peerChoice >= book.count
                 ? 0
                 : peerChoice;
  } else if (page == Page::ReportConsent) {
    if (k != Key::Ok)
      return;
    reportEpoch = linkGeneration();
    if (!canTransfer()) {
      show("Connect the App");
      return;
    }
    if (!handoff.allow(inbox, senderSerial, now, true)) {
      show("Message expired");
      return;
    }
    go(Page::ReportWait);
  } else if (page == Page::Sender || page == Page::ChannelNodes ||
             (page == Page::Nodes && peers.count) ||
             (page == Page::ContactsList && localRecord.contacts.count)) {
    const bool saved = page == Page::ContactsList;
    auto &book = localRecord.contacts;
    if (page == Page::Sender) {
      if (k == Key::Hash) {
        go(Page::ReportConsent);
        return;
      }
      if (!senderKnown && k != Key::Del) {
        show("Key not heard");
        return;
      }
    } else if (page == Page::ChannelNodes) {
      if (!channelNodes.refresh(peers, prefs, active, k))
        return;
      choice = channelNodes.slot;
    } else
      move(choice, saved ? book.count : peers.count, k);
    peerOrigin = page;
    peerChoice = choice;
    if (saved) {
      recipient = Peer{};
      memcpy(recipient.key, book.entries[choice].key, 32);
      digest(recipient.key, recipient.id);
    } else if (page == Page::ChannelNodes) {
      recipient = peers[channelNodes.slot];
      strcpy(recipient.tag, active);
    } else if (page == Page::Nodes)
      recipient = peers[choice];
    if (k == Key::Left) {
      const char *old = book.name(recipient.key);
      editor.load(old ? old : "");
      go(Page::EditLabel);
      return;
    }
    if (saved && k == Key::Del) {
      go(Page::RemoveContact);
      return;
    }
    if (k == Key::Right) {
      go(Page::PublicKey);
    }
    if (k == Key::Del) {
      if (prefs.ignores(recipient.id)) {
        go(Page::Unignore);
        while (choice < prefs.blockedCount &&
               memcmp(prefs.blocked[choice], recipient.id, 8))
          ++choice;
      } else
        go(Page::Reason);
      return;
    }
    if (k == Key::Ok) {
      go(Page::Direct);
    }
  } else if (page == Page::Device) {
    if (k == Key::Left || k == Key::Up)
      choice = (choice + 2) % 3;
    if (k == Key::Right || k == Key::Down || k == Key::Ok)
      choice = (choice + 1) % 3;
  } else if (page == Page::Settings) {
    const auto action =
        advanced.key(k, MioHereBusinessSettings::read(*mesh->getNodePrefs()),
                     localRecord.timing);
    if (action == BusinessMenu::Close) {
      go(Page::Home);
      return;
    }
    if (action == BusinessMenu::SaveTiming) {
      auto old = localRecord.timing;
      localRecord.timing = advanced.timing;
      if (!persist()) {
        localRecord.timing = old;
        return;
      }
      nearby.window(localRecord.timing.window());
      if (discovery)
        nextAdvert = now + localRecord.timing.delayMs(
                               random(2 * localRecord.timing.spreadMs() + 1));
      advanced.saved();
      show("Timing saved");
      return;
    }
    if (action != BusinessMenu::SaveRouting)
      return;
    const auto &tuning = advanced.routing;
    if (!miohere_issuance_ready() || !tuning.valid()) {
      show("Check auth / time");
      return;
    }
    auto &live = *mesh->getNodePrefs();
    const auto before = MioHereBusinessSettings::read(live);
    tuning.apply(live);
    static NodePrefs check;
    check.path_hash_mode = 255;
    bool saved = store.savePrefs(live);
    if (saved)
      store.loadPrefs(check);
    if (!saved || MioHereBusinessSettings::read(check) != tuning) {
      before.apply(live);
      if (saved)
        store.savePrefs(live);
      show("Not saved. Retry");
    } else {
      advanced.saved();
      show("Routing saved");
    }
  }
}
bool *readAfterPaint = nullptr;
void render() {
  if (page == Page::Avatar || page == Page::Emoji) {
    panel.picker(picker.id, finnish, status);
    return;
  }
  View v;
  v.finnish = finnish;
  if (page == Page::Home) {
    unsigned news = 0, unread = 0, privateUnread = 0;
    for (unsigned i = 0; i < feeds.count; ++i)
      news += feeds.sources[i].news.unread();
    for (unsigned i = 0; i < inbox.size; ++i) {
      const auto &m = inbox.newest(i);
      if (m.unread) {
        ++unread;
        if (m.privateChat)
          ++privateUnread;
      }
    }
    home.paint(v, {unread, privateUnread, news, discovery, companionConnected,
                   miohere_issuance_ready(),
                   bool((elapsedMs() / 4000) % 2)});
  } else if (page == Page::CheckKeys) {
    char progress[20];
    keyCheck.progress(progress);
    v.line(0, "%s %u/%u", tr("Key test"), keyCheck.count(), KeyCheck::total);
    v.line(1, "%s %s", tr("Key"), keyCheck.name());
    v.line(2, "%s", progress);
    v.line(3, "%s",
           tr(panel.matrixReady() ? "Keypad connected" : "Check keypad"));
    v.line(4, "%s",
           tr(panel.physicalBack() ? "Back pin: GPIO" : "Back pin: NFC"));
    v.line(5, "%s", tr("Hold DEL to go back"));
  } else if (page == Page::AlertsMenu || page == Page::TagAlerts) {
    bool local = page == Page::TagAlerts;
    auto &alerts = localRecord.alerts;
    unsigned mask =
        local ? alerts.mask(active) : alerts.direct + 2 * alerts.bulletin;
    v.line(0, "%s", local ? active : tr("Alerts"));
    v.line(1, "%s %s", tr(local ? "Messages" : "Private message"),
           tr(mask & 1 ? "on" : "off"));
    v.line(2, "%s %s", tr(local ? "New nodes" : "Signed feeds"),
           tr(mask & 2 ? "on" : "off"));
    v.focus = choice + 1;
    if (!local)
      v.line(4, "%s", tr("Tags: Left for sound"));
    v.line(5, "%s", tr("OK Toggle"));
  } else if (page == Page::Reason) {
    const char *items[5];
    for (unsigned i = 0; i < 5; i++)
      items[i] = tr(reasons[i]);
    v.menu(tr("Ignore reason"), items, 5, choice);
  } else if (page == Page::CustomReason) {
    v.compose(editor, tr("Ignore reason"), 48);
  } else if (page == Page::Ignored || page == Page::Unignore) {
    v.line(0, "%s %u/%u", tr("Ignored"), prefs.blockedCount ? choice + 1 : 0,
           prefs.blockedCount);
    if (choice < prefs.blockedCount) {
      auto id = prefs.blocked[choice];
      for (unsigned i = 0; i < 8; i++)
        snprintf(v.rows[1] + i * 2, 3, "%02X", id[i]);
      auto &detail = localRecord.reasons.rows[choice];
      if (detail.kind == Reasons::Other) {
        for (unsigned i = 0; i < 3; ++i)
          slice(v.rows[i + 2], detail.note, i * 20, 20);
      } else
        v.line(2, "%s", tr(reasons[detail.kind]));
      v.line(5, "%s",
             tr(page == Page::Unignore ? "OK Allow  Back No"
                                       : "< Edit  OK Unignore"));
    } else
      v.line(2, "%s", tr("No ignored nodes"));
  } else if (page == Page::Feeds) {
    char labels[8][rowBytes]{};
    const char *items[10] = {tr("Add signing key")};
    for (unsigned i = 0; i < feeds.count; ++i) {
      auto &feed = feeds.sources[i];
      unsigned unread = feed.news.unread();
      char label[rowBytes]{};
      if (feed.grant.delegated)
        slice(label, feed.grant.label, 0, unread ? 17 : 21);
      else
        snprintf(label, sizeof(label), "%02X%02X..%02X%02X", feed.key[0],
                 feed.key[1], feed.key[30], feed.key[31]);
      if (unread)
        snprintf(labels[i], rowBytes, "(%u) %.34s", unread, label);
      else
        memcpy(labels[i], label, rowBytes);
      items[i + 1] = labels[i];
    }
    if (catalogCount)
      items[feeds.count + 1] = tr("Offline directory");
    v.menu(tr("Signed feeds"), items, feeds.count + 1 + (catalogCount ? 1 : 0),
           choice);
    if (choice && choice <= feeds.count)
      v.line(5, tr("OK Read  DEL Remove"));
  } else if ((page == Page::Directory || page == Page::Subscribe) &&
             catalogCount) {
    const auto &entry = catalog[choice];
    char name[33]{};
    entry.name(name);
    if (page == Page::Subscribe) {
      v.line(0, "%s", tr("Subscribe?"));
      slice(v.rows[1], name, 0, 21);
      slice(v.rows[2], name, 21, 21);
      v.line(3, "%02X%02X..%02X%02X", entry.data[32], entry.data[33],
             entry.data[62], entry.data[63]);
      v.line(4, "%s",
             tr(miohere_issuance_ready() &&
                        entry.current(rtc_clock.getCurrentTime())
                    ? "MioHere verified"
                    : "Check auth / time"));
      v.line(5, "%s", tr("OK Save  Back Cancel"));
    } else {
      v.line(0, "%u/%u %s", choice + 1, catalogCount, name);
      for (unsigned i = 0; i < 3; ++i)
        slice(v.rows[1 + i], entry.description, pageOffset * 63 + i * 21, 21);
      unsigned pages = (glyphs(entry.description) + 62) / 63;
      if (pages > 1)
        v.line(4, "< %u/%u >", pageOffset + 1, pages);
      v.line(5, "%s", tr("OK Review  Back Exit"));
    }
  } else if (page == Page::ImportKey) {
    v.compose(editor, tr("Ed25519 key (hex)"), 64);
  } else if (page == Page::Unfollow) {
    v.line(0, tr("Remove signing key?"));
    const auto &src = feeds.sources[index];
    if (src.grant.delegated) {
      slice(v.rows[1], src.grant.label, 0, 21);
      slice(v.rows[2], src.grant.label, 21, 21);
    }
    v.line(3, "%02X%02X..%02X%02X", src.key[0], src.key[1], src.key[30],
           src.key[31]);
    v.line(4, "%s %u", tr("Unread"), src.news.unread());
    v.line(5, tr("OK Remove  Back No"));
  } else if (page == Page::FeedKey) {
    auto &feed = feeds.sources[index];
    v.line(0, "%s", tr(endorsed(feed) ? "MioHere verified" : "Not verified"));
    for (unsigned i = 0; i < 32; ++i)
      snprintf(v.rows[1 + i / 8] + 2 * (i % 8), 3, "%02X", feed.key[i]);
    v.line(5, tr("< News"));
  } else if (page == Page::FeedDetail) {
    auto &feed = feeds.sources[index];
    auto &news = feed.news;
    auto now = rtc_clock.getCurrentTime();
    v.line(0, "%s",
           tr(!feed.grant.permits(now, now) ? "Grant expired"
              : news.size()                 ? "Signature verified"
                                            : "No signed news"));
    if (!bulletin.refresh(news)) {
      page = Page::Feeds;
      choice = index + 1;
      v.line(0, "%s", tr("Message expired"));
    } else if (news.size()) {
      auto &item = news.at(bulletin.position);
      unsigned minutes = item.received / 60;
      MessageLayout layout(item.text);
      if (layout.mixed) {
        v.line(1, "%u/%u %02u:%02u UTC", bulletin.position + 1, news.size(),
               minutes / 60 % 24, minutes % 60);
        v.line(5, "< %u/%u >  OK %s", pageOffset + 1, layout.pages, tr("Key"));
        if (pageOffset + 1 == layout.pages)
          readAfterPaint = &item.unread;
        panel.mixedText(v.rows, item.text, ~0u, pageOffset, false);
        return;
      }
      for (unsigned i = 0; i < 4; ++i)
        slice(v.rows[i + 1], item.text, i * 18, 18);
      v.line(5, "%u/%u %02u:%02u UTC >%s", bulletin.position + 1, news.size(),
             minutes / 60 % 24, minutes % 60, tr("Key"));
      readAfterPaint = &item.unread;
    } else
      v.line(5, tr("> Imported key"));
  } else if (page == Page::Tags) {
    char names[MAX_GROUP_CHANNELS][17];
    auto n = tags(names);
    const char *entries[MAX_GROUP_CHANNELS + 1] = {tr("Add Tag")};
    for (unsigned i = 0; i < n; ++i)
      entries[i + 1] = names[i];
    if (choice > n)
      choice = 0;
    strcpy(displayedTag, choice ? names[choice - 1] : "");
    v.menu(tr("Tag channels"), entries, n + 1, choice);
    // Reuse the four visible menu rows instead of reserving a buffer per slot.
    unsigned first = choice + 1 - v.focus;
    for (unsigned row = 1; row <= 4; ++row) {
      unsigned item = first + row - 1;
      if (!item || item > n)
        continue;
      unsigned unread = TagHistory::unread(inbox, entries[item]);
      if (unread)
        v.line(row, "%s (%u)", entries[item], unread);
    }
    if (choice)
      v.line(0, "%s %u  < %s", tr("Recent"),
             nearby.count(displayedTag, rtc_clock.getCurrentTime()),
             tr("Sound"));
    if (choice)
      v.line(5, "%s >%s DEL",
             prefs.shares(names[choice - 1]) ? tr("* Unshare") : tr("* Share"),
             tr("Map"));
  } else if (page == Page::Withdraw) {
    v.line(0, "%s", tr("Withdraw area"));
    v.line(1, "%s", tr("All radio Tags"));
    v.line(2, "%s", tr("No GPS needed"));
    v.line(3, "%s", tr("Delivery may fail"));
    v.line(5, "%s", tr("OK Remove  Back No"));
  } else if (page == Page::AreaWait || page == Page::AreaSetup) {
    v.line(0, "#%s", active);
    v.line(1, "%s", tr("Approximate only"));
    v.line(2, "%s %u km %s", page == Page::AreaSetup ? "<" : "", zooms[choice],
           page == Page::AreaSetup ? ">" : "");
    v.line(3, "%s", tr("One public area"));
    if (page == Page::AreaSetup) {
      v.line(4, "%s", tr("GPS off by default"));
      v.line(5, "%s", tr("OK Locate  Back Exit"));
    } else if (gps.fix.state == AreaFix::Preview) {
      v.line(4, "%s", tr("Share once?"));
      v.line(5, "%s", tr("OK Send  Back Cancel"));
      previewShown = true;
    } else {
      v.line(4, "%s", tr("Finding GPS fix"));
      v.line(5, "%s", tr("Back Cancel"));
    }
  } else if (page == Page::EraseMap) {
    v.line(0, "%s", tr("Remove offline map?"));
    v.line(5, "%s", tr("OK Remove  Back No"));
  } else if (page == Page::MapView) {
    if (!sheet.loaded()) {
      v.line(0, "%s", tr("Offline map"));
      v.line(2, "%s", tr("Open map in App"));
      v.line(3, "%s", tr("Map tools > Copy"));
      v.line(5, "%s", tr("Back Home"));
    } else {
      uint8_t grid[4][20]{};
      if (overlay)
        heat.areas(active, rtc_clock.getCurrentTime(), [&](const Area &a) {
          int x, y;
          if (!sheet.project(a.latitude(), a.longitude(), x, y))
            return;
          x -= mapLeft;
          y -= mapTop;
          if (unsigned(x) < 120 && unsigned(y) < 40)
            ++grid[y / 10][x / 6];
        });
      if (choice && choice <= sheet.count())
        v.line(0, "%s",
               reinterpret_cast<const char *>(sheet.place(choice - 1) + 2));
      else if (overlay)
        v.line(0, "#%s", active);
      else
        v.line(0, "%s", tr("Offline map"));
      v.line(5, "©OSM  OK/* POI  DEL");
      panel.density(v.rows, grid, &sheet, mapLeft, mapTop, choice);
      return;
    }
  } else if (page == Page::Heat) {
    uint8_t grid[4][20]{};
    auto count =
        heat.project(active, rtc_clock.getCurrentTime(), zooms[choice], grid);
    v.line(0, "#%s", active);
    v.line(5, "<%ukm> %u %s", zooms[choice], count,
           tr(sheet.loaded() ? "#Map OK" : "OK Area"));
    if (count) {
      panel.density(v.rows, grid);
      return;
    }
    v.line(2, tr("No recent areas"));
    v.line(3, tr("Approximate only"));
  } else if (page == Page::Remove) {
    v.line(0, tr("Stop listening?"));
    v.line(2, "#%s", active);
    v.line(5, tr("OK Stop  Back Cancel"));
  } else if (page == Page::EditLabel) {
    v.compose(editor, tr("Local label"), Contacts::limit);
    v.line(5, "%s", tr("OK Save  Back Cancel"));
  } else if (page == Page::ContactsList || page == Page::RemoveContact) {
    auto &book = localRecord.contacts;
    bool remove = page == Page::RemoveContact;
    if (!book.count)
      v.line(0, "%s", tr("No contacts"));
    else {
      unsigned at = remove ? peerChoice : choice;
      auto &entry = book.entries[at];
      uint8_t id[8];
      digest(entry.key, id);
      if (remove)
        v.line(0, "%s", tr("Remove contact?"));
      else
        v.line(0, "%s %u/%u", tr("Contacts"), at + 1, book.count);
      v.line(1, "%s", entry.label);
      v.line(2, "%02X%02X..%02X%02X", id[0], id[1], id[6], id[7]);
      if (!remove)
        v.line(4, "%s", tr("DEL Remove  > Key"));
      v.line(5, "%s",
             tr(remove ? "OK Remove  Back No" : "< Label  OK Message"));
    }
  } else if (page == Page::PublicKey) {
    v.line(0, tr("Node public key"));
    for (int i = 0; i < 32; i++)
      snprintf(v.rows[1 + i / 8] + 2 * (i % 8), 3, "%02X", recipient.key[i]);
    v.line(5, "<");
  } else if (page == Page::Add || page == Page::Channel ||
             page == Page::Direct) {
    v.compose(editor,
              page == Page::Add ? tr("New Tag")
              : page == Page::Direct
                  ? (localRecord.contacts.name(recipient.key)
                         ? localRecord.contacts.name(recipient.key)
                         : tr("Private message"))
                  : active,
              page == Page::Add ? 16 : messageLimit(page));
  } else if (page == Page::Device && choice == 2) {
    RadioStatus::display(v, "Bluetooth", RadioStatus::bluetooth(readLink()));
  } else if (page == Page::Device) {
    uint8_t raw[RadioStatus::statusBytes]{};
    const auto size = miohere_issuance_status(raw, sizeof(raw));
    const auto guide = RadioStatus::access(RadioStatus::decode(raw, size));
    if (choice == 1) {
      RadioStatus::display(v, "Authorization", guide);
      if (syncAge() != UINT32_MAX && miohere_issuance_ready()) {
        auto utc = rtc_clock.getCurrentTime();
        v.line(3, "%02u:%02u:%02u UTC", unsigned(utc / 3600 % 24),
               unsigned(utc / 60 % 60), unsigned(utc % 60));
        v.line(4, "%s %lu min", tr("Sync age"),
               (unsigned long)(syncAge() / 60));
      }
      panel.paint(v.rows, v.focus, 0);
      return;
    }
    uint8_t id[8];
    digest(mesh->self_id.pub_key, id);
    v.line(0, "MioHere T9");
    v.line(1, "%s", FIRMWARE_VERSION);
    v.line(2, "%s %02X%02X..%02X%02X", tr("Node"), id[0], id[1], id[6], id[7]);
    int mv = board.getBattMilliVolts();
    if (mv > 0 && mv <= 4500)
      v.line(3, "%d%% %s %d mV", constrain((mv - 3000) / 12, 0, 100),
             tr("est."), mv);
    else
      v.line(3, tr("Battery unknown"));
    v.line(4, "%s", tr(guide.title));
    v.line(5, "%s", tr("< > Pages  Back Home"));
  } else if (page == Page::Chats) {
    if (!chats.refresh(inbox)) {
      chats.reset();
      v.line(0, "%s", tr(chats.count ? "Refresh chats" : "No chats"));
    } else {
      const auto &m = inbox.newest(chats.position());
      const char *label = localRecord.contacts.name(m.peer);
      v.line(0, "%s %u/%u", tr("Chats"), chats.choice + 1, chats.count);
      v.line(1, "%02X%02X %s", m.node[0], m.node[1], label ? label : "");
      if (m.tag[0])
        v.line(2, "#%s", m.tag);
      v.line(3, "%s %u", tr("Unread"), chats.unread);
      v.line(4, "%s", tr("< Label    > Key"));
      v.line(5, "%s", tr("OK Open    Back Exit"));
    }
  } else if (page == Page::Inbox || page == Page::Thread ||
             page == Page::TagReader) {
    const bool tag = page == Page::TagReader;
    if (tag) {
      if (!history.refresh(inbox, active)) {
        go(Page::Tags);
        show("Message expired");
        v.line(0, "%s", status);
        panel.paint(v.rows, v.focus, 0);
        return;
      }
      if (!history.length) {
        v.line(0, "#%s", active);
        v.line(2, "%s", tr("No messages"));
        v.line(3, "%s", tr("# Nodes"));
        v.line(5, "%s", tr("OK Write  Back Tags"));
        panel.paint(v.rows, v.focus, 0);
        return;
      }
      index = history.position;
    }
    bool thread = page == Page::Thread;
    if (thread && !chats.refresh(inbox, Key::None, true)) {
      chats.reset();
      go(Page::Chats);
      show("Message expired");
      v.line(0, "%s", status);
      panel.paint(v.rows, v.focus, 0);
      return;
    }
    if (thread)
      index = chats.position();
    if (tag)
      v.line(0, "%s %u/%u UTC", tr("Tag"), history.cursor + 1, history.length);
    else
      v.line(0, "%s %u/%u UTC", tr(thread ? "Chats" : "Messages"),
             thread ? chats.cursor + 1 : (inbox.size ? index + 1 : 0),
             thread ? chats.length : inbox.size);
    if (inbox.size) {
      auto &m = inbox.newest(index);
      if (m.privateChat) {
        auto name = localRecord.contacts.name(m.peer);
        v.line(1, "%s %02X%02X %s", m.state == Message::Received ? "<" : ">",
               m.node[0], m.node[1], name ? name : "DM");
      } else {
        v.line(1, "%02X%02X %.16s", m.node[0], m.node[1], m.tag);
        v.line(0, "%s %u/%u UTC",
               tr(m.state == Message::Received ? "*ID #Nodes" : "# Nodes"),
               tag ? history.cursor + 1 : index + 1,
               tag ? history.length : inbox.size);
      }

      const char *state[] = {tr("Received"), tr("Queued"), tr("Waiting"),
                             tr("Delivered"), tr("No confirmation")};
      unsigned pages = conversationPages(m.body, pageOffset, v.rows + 2);
      if (pageOffset + 1 >= pages)
        readAfterPaint = &m.unread;
      unsigned minute = m.timestamp / 60;
      v.line(5, "%02u:%02u %s", minute / 60 % 24, minute % 60, state[m.state]);
      if (pages > 1) {
        unsigned at = glyphs(v.rows[0]);
        if (!m.privateChat) {
          v.line(0, "%s <%u/%u> UTC",
                 tr(m.state == Message::Received ? "*ID #Nodes" : "# Nodes"),
                 pageOffset + 1, pages);
        } else if (at <= 15)
          snprintf(v.rows[0] + strlen(v.rows[0]), rowBytes - strlen(v.rows[0]),
                   " %u/%u", pageOffset + 1, pages);
        else
          v.line(0, "%s %u/%u UTC", tr("Page"), pageOffset + 1, pages);
      }
      if (status[0])
        v.line(5, "%s", status);
      panel.conversation(v.rows, m.body, pageOffset,
                         m.state != Message::Received);
      return;
    }
  } else if (page == Page::ReportConsent || page == Page::ReportWait) {
    bool waiting = page == Page::ReportWait;
    v.line(0, "%s", tr("Report message"));
    v.line(1, "#%s", recipient.tag);
    v.line(2, "%s %02X%02X..%02X%02X", tr("Node"), recipient.id[0],
           recipient.id[1], recipient.id[6], recipient.id[7]);
    v.line(3, "%s", tr(waiting ? "App > Device" : "Text, node and time"));
    v.line(4, "%s", tr(waiting ? "Read within 60 s" : "To paired phone only"));
    v.line(5, "%s", tr(waiting ? "Back Cancel" : "OK Allow  Back Cancel"));
  } else if (page == Page::ChannelNodes) {
    if (!channelNodes.refresh(peers, prefs, active)) {
      v.line(0, "#%s", active);
      v.line(2, "%s", tr("No nodes heard"));
    } else {
      const auto &peer = peers[channelNodes.slot];
      const auto *name = localRecord.contacts.name(peer.key);
      v.line(0, "%s %u/%u", tr("Nodes"), channelNodes.position + 1,
             channelNodes.count);
      v.line(1, "%02X%02X..%02X%02X", peer.id[0], peer.id[1], peer.id[6],
             peer.id[7]);
      v.line(2, "#%s", active);
      if (name)
        v.line(3, "%s", name);
      else if (peer.hops != 255)
        v.line(3, "%s %u", tr("Hops"), peer.hops & 63);
      v.line(4, "DEL %s >%s", tr("Ignore"), tr("Key"));
      v.line(5, "%s", tr("< Label  OK Message"));
    }
  } else if (page == Page::Nodes || page == Page::Sender) {
    bool detail = page == Page::Sender;
    if (detail)
      v.line(0, "%s  #%s", tr("Sender"), tr("Report"));
    else
      v.line(0, "%s %u", tr("Heard nodes"), peers.count);
    if (detail || peers.count) {
      const auto &peer = detail ? recipient : peers[choice];
      if (detail && !senderKnown) {
        for (int i = 0; i < 8; i++)
          snprintf(v.rows[1] + 2 * i, 3, "%02X", peer.id[i]);
        v.line(2, "#%s", peer.tag);
        v.line(3, "%s", tr("Key not heard"));
        if (peer.hops != 255)
          v.line(4, "%s %u", tr("Hops"), peer.hops & 63);
        v.line(5, "DEL %s",
               prefs.ignores(peer.id) ? tr("Unignore") : tr("Ignore"));
        panel.paint(v.rows, v.focus, 0);
        return;
      }
      if (!detail)
        if (auto label = localRecord.contacts.name(peer.key))
          v.line(0, "%s", label);
      v.line(1, "%s %02X%02X..%02X%02X", tr("Node"), peer.id[0], peer.id[1],
             peer.id[6], peer.id[7]);
      if (peer.tag[0])
        v.line(2, "#%s", peer.tag);
      if (peer.hops != 255)
        v.line(3, "%s %u", tr("Hops"), peer.hops & 63);
      v.line(4, "DEL %s >%s",
             prefs.ignores(peer.id) ? tr("Unignore") : tr("Ignore"), tr("Key"));
      v.line(5, "%s", tr("< Label  OK Message"));
    }
  } else if (page == Page::Settings) {
    advanced.paint(v,
                   {mesh->getNumSentFlood(), mesh->getNumRecvFlood(),
                    mesh->getNumSentDirect(), mesh->getNumRecvDirect(),
                    uint32_t(mesh->getTotalAirTime()),
                    uint32_t(mesh->getReceiveAirTime()),
                    uint32_t(mesh->getRemainingTxBudget()), uptimeSeconds()});
  }
  const bool writing = page == Page::Channel || page == Page::Direct;
  if (writing)
    v.line(5, "%s", tr("Up Emoji  OK Send"));
  if (status[0])
    v.line(5, "%s", status);
  if (writing) {
    MessageLayout layout(editor.text(), editor.cursor());
    if (layout.mixed) {
      panel.mixedText(v.rows, editor.text(), editor.cursor(), layout.caretPage,
                      true);
      return;
    }
  }
  unsigned avatar = 0;
  if (page == Page::Sender)
    avatar = recipient.avatar;
  if (page == Page::ChannelNodes && channelNodes.slot < peers.count)
    avatar = peers[channelNodes.slot].avatar;
  if (page == Page::Nodes && peers.count)
    avatar = peers[choice].avatar;
  if (page == Page::Device && choice == 0)
    avatar = localRecord.avatarId();
  panel.paint(v.rows, v.focus, avatar,
              page != Page::Home && page != Page::CheckKeys);
}
} // namespace
static bool verifyGrant(const uint8_t *root, const uint8_t *message,
                        size_t length, const uint8_t *signature) {
  mesh::Identity signer;
  memcpy(signer.pub_key, root, 32);
  return signer.verify(signature, message, length);
}
uint8_t importGrant(const uint8_t *p, size_t size) {
  if (!companionConnected)
    return 1;
  return savePublisher(p, size, false);
}
static uint8_t savePublisher(const uint8_t *p, size_t size, bool local) {
  if (!mesh || !storeReady || !miohere_issuance_ready())
    return 1;
  Grant grant;
  if (!grant.parse(p, size, rtc_clock.getCurrentTime(), verifyGrant))
    return 2;
  unsigned i = 0;
  while (i < feeds.count && memcmp(feeds.sources[i].key, p + 32, 32))
    ++i;
  if (i == 8)
    return 4;
  bool added = i == feeds.count;
  auto &source = feeds.sources[i];
  if (!added &&
      (!source.grant.delegated || memcmp(source.grant.root, grant.root, 32)))
    return 5;
  if (findChannel(feedName, local) < 0)
    return 3;
  auto previous = source;
  if (added) {
    ++feeds.count;
    memcpy(source.key, p + 32, 32);
  }
  source.grant = grant;
  if (!persist()) {
    source = previous;
    if (added)
      --feeds.count;
    return 6;
  }
  dirty = true;
  return 0;
}
int mapChunk(const uint8_t *data, size_t size) {
  if (!companionConnected || !miohere_issuance_ready())
    return -1;
  auto result = sheet.write(data, size, elapsedMs(), linkGeneration());
  if (result >= 0 && data[2]) {
    mapLeft = 68;
    mapTop = 108;
    if (page == Page::MapView || page == Page::EraseMap)
      go(Page::MapView);
    dirty = true;
  }
  return result;
}
size_t takeReport(uint8_t *out, size_t capacity) {
  if (page != Page::ReportWait)
    return 0;
  auto n = handoff.take(inbox, elapsedMs(), canTransfer(), out, capacity);
  handoff.cancel();
  go(Page::Sender);
  show(n ? "Review on phone" : "Sharing cancelled");
  return n;
}
bool keyboardStatus(char *out, size_t capacity) {
  if (!out || !capacity)
    return false;
// Do not expose identifiers, ordinary key presses, payloads or key material.
// OLED type is the selected driver, not a probed controller identity.
#ifdef T9_OLED_SH1106
  constexpr auto driver = "SH1106";
#else
  constexpr auto driver = "SSD1306";
#endif
  bool testing = page == Page::CheckKeys;
  int n = snprintf(
      out, capacity,
      "MKEY "
      "{\"schema\":1,\"target\":\"miohere_t9_keyboard\",\"version\":\"%s\","
      "\"driver\":\"%s\",\"display_address\":%u,\"matrix\":%u,\"back_gpio\":%u,"
      "\"key_test\":%u,\"keys_seen\":%u,\"settings\":%u,\"phone_time\":%u}",
      FIRMWARE_VERSION, driver, panel.displayAddress(),
      unsigned(panel.matrixReady()), unsigned(panel.physicalBack()),
      unsigned(testing), testing ? keyCheck.count() : 0u, unsigned(storeReady),
      unsigned(syncAge() != UINT32_MAX));
  return n > 0 && size_t(n) < capacity;
}
bool listening() { return mesh && miohere_issuance_ready(); }
const uint8_t *ack(uint32_t code) {
  const auto *peer = inbox.acknowledge(code);
  if (peer)
    dirty = true;
  return peer;
}
bool acceptDirect(const uint8_t *key) {
  if (!storeReady || !listening() || !memcmp(key, mesh->self_id.pub_key, 32))
    return false;
  uint8_t id[8];
  digest(key, id);
  return !prefs.ignores(id);
}
unsigned directKeys(const uint8_t *hint, uint8_t (*dest)[32],
                    unsigned capacity) {
  static_assert(PATH_HASH_SIZE == 1 && PUB_KEY_SIZE == 32,
                "Check MeshCore peer lookup");
  if (!storeReady || !mesh)
    return 0;
  return collectKeys(peers, localRecord.contacts, mesh->self_id.pub_key, *hint,
                     dest, capacity, [](const uint8_t *key) {
                       return mesh->lookupContactByPubKey(key, 32) != nullptr;
                     });
}
void direct(const uint8_t *key, const char *text) {
  if (!acceptDirect(key))
    return;
  uint8_t id[8];
  digest(key, id);
  auto &peer = peers.hear(key, id, pinnedPeer());
  auto &m = inbox.incoming(rtc_clock.getCurrentTime(),
                           page == Page::Inbox || (page == Page::Direct &&
                                                   peerOrigin == Page::Inbox),
                           index, pageOffset);
  memcpy(m.node, id, 8);
  notifyLocal(localRecord.alerts.direct);
  inbox.bindDirect(m, key, peer.tag);
  snprintf(m.body, sizeof(m.body), "%s", text);
  dirty = true;
}
void receive(uint8_t slot, const uint8_t *data, size_t size, uint8_t hops,
             const uint8_t *packetId, uint32_t sentAt) {
  if (size < 16 || memcmp(data, "IH\1", 3))
    return;
  if (data[3] == 3) {
    ChannelDetails ch{};
    if (!mesh->getChannel(slot, ch) || strcmp(ch.name, feedName))
      return;
    if (feeds.accept(data, size, rtc_clock.getCurrentTime(),
                     [](const uint8_t *key, const uint8_t *id,
                        const uint8_t *msg, size_t length, const uint8_t *sig) {
                       SHA256 sha;
                       uint8_t hash[16];
                       sha.reset();
                       sha.update(key, 32);
                       sha.finalize(hash, 16);
                       if (memcmp(hash, id, 16))
                         return false;
                       mesh::Identity signer;
                       memcpy(signer.pub_key, key, 32);
                       return signer.verify(sig, msg, length);
                     })) {
      notifyLocal(localRecord.alerts.bulletin);
      dirty = true;
    }
    return;
  }
  if (!packetId)
    return;
  uint8_t own[8];
  digest(mesh->self_id.pub_key, own);
  if (!memcmp(own, data + 4, 8) || prefs.ignores(data + 4) ||
      !recent.remember(packetId))
    return;
  if (data[3] == 1) {
    if (nearby.observe(data, size, rtc_clock.getCurrentTime(), sentAt))
      dirty = true;
    return;
  }
  if (data[3] == 6 && size >= 53 && data[50] && data[51] <= 16 &&
      size >= 52u + data[51]) {
    auto &peer = peers.hear(data + 16, data + 4, pinnedPeer());
    peer.avatar = uint16_t(data[48]) | (uint16_t(data[49]) << 8);
    peer.hops = hops;
    memcpy(peer.tag, data + 52, data[51]);
    peer.tag[data[51]] = 0;
    notifyLocal(peer.visits.observe(data + 50, size - 50, localRecord.alerts));
    dirty = true;
    return;
  }
  if (data[3] == 5) {
    if (heat.observe(data, size, rtc_clock.getCurrentTime(), sentAt))
      dirty = true;
    return;
  }
  if (data[3] != 2 || size < 18 || data[17] > 120 ||
      size != 18u + data[16] + data[17] || !data[17] ||
      memchr(data + 18 + data[16], 0, data[17]))
    return;
  ChannelDetails ch{};
  if (!mesh->getChannel(slot, ch))
    return;
  const char *tag = miohere::localTag(ch.name);
  if (!tag)
    return;
  auto &m = inbox.incoming(rtc_clock.getCurrentTime(),
                           page == Page::Inbox || (page == Page::Direct &&
                                                   peerOrigin == Page::Inbox),
                           index, pageOffset);
  m.hops = hops;
  notifyLocal(localRecord.alerts.mask(tag) & Alerts::Message);
  memcpy(m.node, data + 4, 8);
  strcpy(m.tag, tag);
  memcpy(m.body, data + 18 + data[16], data[17]);
  dirty = true;
}
// Keep poll paths separate. GCC 14.2 for nRF52 can fail during RTL
// loop cleanup when these paths inline into one large tick function.
namespace {
static __attribute__((noinline)) void pollPanel(uint32_t now) {
  bool beforePoll = panel.available();
  auto k = panel.poll(now);
  if (beforePoll != panel.available())
    dirty = true;
  const auto action = screenTimer.update(now, k);
  if (action == ScreenTimer::Sleep) {
    if (page == Page::ReportWait) {
      handoff.cancel();
      go(Page::Sender);
    }
    panel.sleep(true);
  }
  if (action == ScreenTimer::Wake) {
    panel.sleep(false);
    dirty = true;
  }
  if (action == ScreenTimer::Dispatch)
    key(k, now);
}
static void pollDiscovery(uint32_t now) {
  if (discovery && int32_t(now - nextAdvert) >= 0) {
    const auto current = selection();
    if (!current.bytes[0]) {
      discovery = false;
      show(announce(current) ? "Discovery off" : "Off. Recall failed");
    } else if (!announce(current)) {
      show("Discovery retry");
      nextAdvert = now + 15000;
    } else {
      nextAdvert = now + localRecord.timing.delayMs(
                             random(2 * localRecord.timing.spreadMs() + 1));
    }
  }
}
static void pollTransfers(uint32_t now, bool connected) {
  if (page == Page::AreaWait) {
    const auto before = gps.fix.state;
    if (companionConnected || !miohere_issuance_ready()) {
      gps.cancel();
      go(Page::AreaSetup);
      show("Sharing cancelled");
    } else {
      gps.poll(now);
      if (gps.fix.state != before)
        dirty = true;
      if (gps.fix.state == AreaFix::Idle) {
        go(Page::AreaSetup);
        show(before == AreaFix::Seeking ? "No GPS fix" : "Fix expired");
      }
    }
  }
  if (page == Page::ReportWait && !handoff.pending(inbox, now, canTransfer())) {
    go(Page::Sender);
    show("Sharing cancelled");
  }
  sheet.expire(now, linkGeneration(), connected);
}
} // namespace
void tick(MyMesh &radio, bool connected) {
  if (companionConnected != connected) {
    companionConnected = connected;
    // Never keep a second discovery broadcaster running under one identity.
    if (connected && discovery) {
      discovery = false;
      show("Use App discovery");
    }
    dirty = true;
  }
  if (!mesh) {
    mesh = &radio;
    panel.begin();
    showingStartup = panel.startup();
    startupAt = elapsedMs();
    storeReady = localRecord.load(prefs, feeds, finnish);
    nearby.window(localRecord.timing.window());
    for (unsigned i = 0; i < feeds.count; ++i) {
      auto &src = feeds.sources[i];
      if (src.grant.delegated && !src.grant.verify(src.key, verifyGrant)) {
        feeds.count = 0;
        storeReady = false;
        break;
      }
    }
    if (!storeReady)
      show("Storage error");
  }
  const uint32_t now = elapsedMs();
  pollTransfers(now, connected);
  pollPanel(now);
  pollDiscovery(now);
  if (showingStartup) {
    if (panel.available() && uint32_t(now - startupAt) < 1100)
      return;
    showingStartup = false;
    dirty = true;
  }
  // Radio work and ACK deadlines continue while the OLED sleeps.
  if (dirty || int32_t(now - refreshAt) >= 0) {
    inbox.expire(now);
    if (!screenTimer.asleep() && panel.available()) {
      readAfterPaint = nullptr;
      render();
      if (panel.available() && readAfterPaint)
        *readAfterPaint = false;
      readAfterPaint = nullptr;
    }
    if (!panel.available() && page != Page::Home) {
      gps.cancel();
      handoff.cancel();
      previewShown = false;
      editor.clear();
      go(Page::Home);
    }
    dirty = false;
    refreshAt = now + 2000;
  }
}
} // namespace handheld
