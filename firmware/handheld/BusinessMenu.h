#pragma once
#include "MioHereBusinessSettings.h"
#include "Timing.h"
#include "Ui.h"
namespace handheld {
struct Traffic {
  uint32_t sentFlood, recvFlood, sentDirect, recvDirect, txMs, rxMs,
      remainingMs, uptime;
};
class BusinessMenu {
  enum Screen {
    Menu,
    Routing,
    Schedule,
    Counters,
    Confirm,
    Conflict
  } screen = Menu,
    previous = Menu;
  unsigned row = 0, field = 0;
  MioHereBusinessSettings baseline;
  void adjust(int step) {
    int v = 0;
    auto change = [&](int value, int low, int high, int factor) {
      v = value + step * factor;
      return v < low ? low : v > high ? high : v;
    };
    switch (field) {
    case 0:
      routing.floodMaxHops = change(routing.floodMaxHops, 1, 64, 1);
      break;
    case 1:
      routing.pathHashBytes = change(routing.pathHashBytes, 1, 3, 1);
      break;
    case 2:
      routing.rxDelayMilli = change(routing.rxDelayMilli, 0, 20000, 100);
      break;
    case 3:
      routing.floodTxDelayMilli =
          change(routing.floodTxDelayMilli, 0, 2000, 50);
      break;
    case 4:
      routing.directTxDelayMilli =
          change(routing.directTxDelayMilli, 0, 2000, 50);
      break;
    }
  }

public:
  enum Action { None, Close, SaveRouting, SaveTiming };
  MioHereBusinessSettings routing;
  Timing timing;
  void saved() { screen = Menu; }
  Action key(Key k, const MioHereBusinessSettings &live, Timing local) {
    if (k == Key::Back) {
      if (screen == Menu)
        return Close;
      screen = screen == Confirm ? previous : Menu;
      return None;
    }
    if (screen == Menu) {
      move(row, 3, k);
      if (k == Key::Ok) {
        screen = row == 0 ? Routing : row == 1 ? Schedule : Counters;
        baseline = routing = live;
        timing = local;
        field = 0;
      }
    } else if (screen == Conflict) {
      if (k == Key::Ok) {
        routing = baseline = live;
        screen = Routing;
      }
    } else if (screen == Counters) {
      if (k == Key::Left || k == Key::Right || k == Key::Ok || k == Key::Down ||
          k == Key::Up)
        field ^= 1;
    } else if (screen == Confirm) {
      if (k == Key::Ok) {
        if (previous == Schedule)
          return SaveTiming;
        if (live != baseline) {
          screen = Conflict;
          return None;
        }
        return SaveRouting;
      }
    } else {
      bool route = screen == Routing;
      move(field, route ? 5 : 2, k);
      if (k == Key::D0) {
        if (route)
          routing = MioHereBusinessSettings{};
        else
          timing = Timing{};
      }
      if (k == Key::Left || k == Key::Right) {
        int step = k == Key::Left ? -1 : 1;
        if (route)
          adjust(step);
        else if (field == 0)
          timing.announce = (timing.announce + 4 + step) % 4;
        else
          timing.recent = (timing.recent + 3 + step) % 3;
      }
      if (route && (k == Key::Hash || k == Key::Star))
        adjust(k == Key::Star ? -10 : 10);
      if (k == Key::Ok) {
        previous = screen;
        screen = Confirm;
      }
    }
    return None;
  }
  void paint(View &v, const Traffic &stats) const {
    auto t = [&](const char *s) { return translate(v.finnish, s); };
    const char decimal = v.finnish ? ',' : '.';
    if (screen == Menu) {
      const char *items[] = {t("Routing"), t("Discovery timing"),
                             t("Radio activity")};
      v.menu(t("Advanced"), items, 3, row);
      return;
    }
    if (screen == Conflict) {
      v.line(0, "%s", t("Routing changed"));
      v.line(2, "%s", t("Nothing overwritten"));
      v.line(5, "%s", t("OK Reload  Back Exit"));
      return;
    }
    if (screen == Counters) {
      v.line(0, "%s %u/2", t("Radio activity"), field + 1);
      if (!field) {
        v.line(1, "TX flood  %lu", (unsigned long)stats.sentFlood);
        v.line(2, "RX flood  %lu", (unsigned long)stats.recvFlood);
        v.line(3, "TX direct %lu", (unsigned long)stats.sentDirect);
        v.line(4, "RX direct %lu", (unsigned long)stats.recvDirect);
      } else {
        v.line(1, "TX %lu ms", (unsigned long)stats.txMs);
        v.line(2, "RX %lu ms", (unsigned long)stats.rxMs);
        v.line(3, "%s %lu ms", t("Budget"), (unsigned long)stats.remainingMs);
        v.line(4, "%s %lu s", t("Uptime"), (unsigned long)stats.uptime);
      }
      v.line(5, "%s", t("< > Pages  Back Exit"));
      return;
    }
    if (screen == Confirm) {
      if (previous == Routing) {
        v.line(0, "%s", t("Save routing?"));
        v.line(1, "%s %u", t("Max hops"), routing.floodMaxHops);
        v.line(2, "%s %u", t("Path hash bytes"), routing.pathHashBytes);
        v.line(3, "RX %u%c%03u", routing.rxDelayMilli / 1000, decimal,
               routing.rxDelayMilli % 1000);
        v.line(4, "F %u%c%03u  D %u%c%03u", routing.floodTxDelayMilli / 1000,
               decimal, routing.floodTxDelayMilli % 1000,
               routing.directTxDelayMilli / 1000, decimal,
               routing.directTxDelayMilli % 1000);
      } else {
        v.line(0, "%s", t("Save timing?"));
        v.line(1, "%s %u s", t("Interval"), timing.interval());
        v.line(2, "%s %u min", t("Recent"), timing.window() / 60);
        v.line(4, "%s", t("This T9 only"));
      }
      v.line(5, "%s", t("OK Save  Back Cancel"));
      return;
    }
    if (screen == Schedule) {
      v.line(0, "%s %u/2", t("Discovery timing"), field + 1);
      v.line(1, "%s", t(field ? "Recent window" : "Interval"));
      if (field)
        v.line(2, "< %u min >", timing.window() / 60);
      else
        v.line(2, "< %u s > +/-20%%", timing.interval());
      v.line(3, "%s", t("This T9 only"));
    } else {
      const char *names[] = {"Max hops", "Path hash bytes", "RX delay factor",
                             "Flood delay factor", "Direct delay factor"};
      const unsigned values[] = {
          routing.floodMaxHops, routing.pathHashBytes, routing.rxDelayMilli,
          routing.floodTxDelayMilli, routing.directTxDelayMilli};
      v.line(0, "%s %u/5", t("Routing"), field + 1);
      v.line(1, "%s", t(names[field]));
      if (field < 2)
        v.line(2, "< %u >", values[field]);
      else
        v.line(2, "< %u%c%03u >", values[field] / 1000, decimal,
               values[field] % 1000);
      v.line(3, "%s", t("* # Larger steps"));
    }
    v.line(4, "%s", t("0 Stage defaults"));
    v.line(5, "%s", t("OK Review  Back Exit"));
  }
};
} // namespace handheld
