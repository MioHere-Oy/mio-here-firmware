#pragma once
#include "Pages.h"
#include "Ui.h"
namespace handheld {
// This table is the source of both navigation and presentation. Actions
// which stay on Home are deliberately separate from navigable pages.
class HomeMenu {
public:
  enum class Action { Open, Discovery, Language };
  struct Entry {
    const char *title;
    Page page;
    Action action;
  };
  struct State {
    unsigned total, direct, news;
    bool discovery, connected, authorized, backHint;
  };
  struct Group {
    const char *title;
    Entry items[4];
  };
  static constexpr Group groups[] = {
      {"MioHere T9",
       {{"Tag channels", Page::Tags, Action::Open},
        {"All messages", Page::Inbox, Action::Open},
        {"Private chats", Page::Chats, Action::Open},
        {"Signed feeds", Page::Feeds, Action::Open}}},
      {"Nodes",
       {{"Heard nodes", Page::Nodes, Action::Open},
        {"Contacts", Page::ContactsList, Action::Open},
        {"Ignored nodes", Page::Ignored, Action::Open},
        {"Avatar", Page::Avatar, Action::Open}}},
      {"Nearby",
       {{"Discovery", Page::Home, Action::Discovery},
        {"Offline map", Page::MapView, Action::Open},
        {"Withdraw area", Page::Withdraw, Action::Open},
        {"Alerts", Page::AlertsMenu, Action::Open}}},
      {"Settings",
       {{"Radio details", Page::Device, Action::Open},
        {"Advanced", Page::Settings, Action::Open},
        {"Language", Page::Home, Action::Language},
        {"Key test", Page::CheckKeys, Action::Open}}}};
  static constexpr unsigned groupCount = sizeof(groups) / sizeof(groups[0]);
  static constexpr unsigned rows = sizeof(groups[0].items) / sizeof(Entry);
  static constexpr unsigned count = rows * groupCount;
  static_assert(groupCount == 4 && rows == 4,
                "Update keypad and OLED layout together");

private:
  unsigned selected = 0;

public:
  unsigned position() const { return selected; }
  const Entry &entry() const {
    return groups[selected / rows].items[selected % rows];
  }
  bool press(Key k) {
    if (k == Key::Ok)
      return true;
    if (k == Key::Back)
      selected = 0;
    else if (k >= Key::D1 && k <= Key::D4)
      selected = (unsigned(k) - unsigned(Key::D1)) * rows;
    else if (k == Key::Left)
      selected = (selected + count - rows) % count;
    else if (k == Key::Right)
      selected = (selected + rows) % count;
    else
      move(selected, count, k);
    return false;
  }
  void paint(View &view, const State &state) const {
    auto tr = [&](const char *key) { return translate(view.finnish, key); };
    unsigned group = selected / rows;
    const char *title = tr(groups[group].title);
    const unsigned len = glyphs(title);
    const unsigned padding = len < 14 ? 14 - len : 0;
    view.line(0, "%s%*s< %u/%u >", title, int(padding), "", group + 1,
              groupCount);
    view.focus = 1 + selected % rows;
    for (unsigned row = 0; row < rows; row++) {
      const auto &item = groups[group].items[row];
      unsigned unread = item.page == Page::Inbox   ? state.total
                        : item.page == Page::Chats ? state.direct
                        : item.page == Page::Feeds ? state.news
                                                   : 0;
      if (unread)
        view.line(row + 1, "%s (%u)", tr(item.title), unread);
      else if (item.action == Action::Language)
        view.line(row + 1, "%s  %s", tr(item.title),
                  view.finnish ? "Suomi" : "English");
      else if (item.action == Action::Discovery)
        view.line(row + 1, "%s  %s", tr(item.title),
                  state.connected ? "App" : tr(state.discovery ? "on" : "off"));
      else
        view.line(row + 1, "%s", tr(item.title));
    }
    const char *hint = state.backHint      ? "Hold DEL to go back"
                       : !state.authorized ? "Check Device"
                       : state.connected   ? "Phone connected"
                       : state.discovery   ? "Discovery on"
                                           : "Discovery off";
    if (state.authorized && !state.backHint && group == 2) {
      if (entry().action == Action::Discovery)
        hint = state.connected   ? "Use App discovery"
               : state.discovery ? "OK Stop discovery"
                                 : "OK Start discovery";
      else
        hint = "1-4 Pages  OK Open";
    }
    view.line(5, "%s", tr(hint));
  }
};
} // namespace handheld
