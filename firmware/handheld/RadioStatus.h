#pragma once
#include "LinkStatus.h"
#include "Ui.h"
#include "ihere/security/issuance_state.hpp"
namespace handheld {
struct RadioStatus {
  using State = ihere::security::IssuanceState;
  static constexpr unsigned statusBytes = 102;
  enum Access { Unknown, Recovery, Time, Ready, Dates };
  static Access decode(const uint8_t *bytes, size_t n) {
    if (!bytes || n != statusBytes || bytes[1] > 1)
      return Unknown;
    switch (static_cast<State>(bytes[0])) {
    case State::RecoveryRequired:
      return Recovery;
    case State::PhoneTimeRequired:
      return !bytes[1] ? Time : Unknown;
    case State::Ready:
      return bytes[1] ? Ready : Unknown;
    case State::Expired:
      return bytes[1] ? Dates : Unknown;
    }
    return Unknown;
  }
  struct Guide {
    const char *title, *first, *second, *third;
  };
  static Guide access(Access state) {
    switch (state) {
    case Recovery:
      return {"Check device keys", "Open MioHere App", "Recovery credentials",
              "Or contact support"};
    case Time:
      return {"Time needed", "Connect the App", "to sync phone time",
              "Then retry"};
    case Dates:
      return {"Outside valid dates", "Check phone time", "Reconnect the App",
              "Or contact support"};
    case Ready:
      return {"Authorized", "Phone time synced", "Radio access ready", ""};
    default:
      return {"Status unavailable", "Reconnect the App", "Or contact support",
              ""};
    }
  }

  static Guide bluetooth(Link s) {
    if (!s.storage)
      return {"Pairing data error", "Contact support", "", ""};
    if (s.connected && s.owner)
      return {"Phone connected", "To change phones", "unpair in the App",
              "or reset with RST"};
    if (s.linked || s.connected)
      return {"Connecting", "Check your phone", "Wait for pairing", ""};
    if (s.owner)
      return {"Phone paired",
              s.advertising ? "Waiting to reconnect" : "Not advertising",
              "Use paired phone", "RST clears pairing"};
    if (!s.window)
      return {"Pairing closed", "Press RST once", "to pair a phone", ""};
    if (!s.advertising)
      return {"Not advertising", "Check again shortly", "", ""};
    return {"Pairing open", "Open MioHere App", "Scan for radios",
            "Choose MioHere T9"};
  }
  static void display(View &v, const char *heading, Guide guide) {
    v.line(0, "%s", translate(v.finnish, heading));
    const char *rows[] = {guide.title, guide.first, guide.second, guide.third};
    for (unsigned i = 0; i < 4; i++)
      v.line(i + 1, "%s", translate(v.finnish, rows[i]));
    v.line(5, "%s", translate(v.finnish, "< > Pages  Back Home"));
  }
};
} // namespace handheld
