#pragma once
#include "Ui.h"
namespace handheld {
// Only an ephemeral reference into the local inbox. No queue or persistent
// copy.
class ReportSelection {
  bool armed = false;
  uint32_t serial = 0, started = 0;

public:
  static constexpr unsigned maxFrame = 133;
  void cancel() {
    armed = false;
    serial = started = 0;
  }
  template <unsigned N> static const Message *find(Inbox<N> &box, uint32_t id) {
    for (unsigned i = 0; i < box.size; ++i) {
      auto &m = box.newest(i);
      if (m.serial != id)
        continue;
      if (m.privateChat || m.state != Message::Received || !m.timestamp ||
          !m.body[0] || !memchr(m.body, 0, 121))
        return nullptr;
      return &m;
    }
    return nullptr;
  }
  template <unsigned N>
  bool allow(Inbox<N> &box, uint32_t id, uint32_t now, bool owner) {
    cancel();
    if (!owner || !find(box, id))
      return false;
    serial = id;
    started = now;
    armed = true;
    return true;
  }
  template <unsigned N>
  const Message *pending(Inbox<N> &box, uint32_t now, bool owner) {
    if (!armed)
      return nullptr;
    const auto *m =
        owner && uint32_t(now - started) < 60000 ? find(box, serial) : nullptr;
    if (!m)
      cancel();
    return m;
  }
  template <unsigned N>
  size_t take(Inbox<N> &box, uint32_t now, bool owner, uint8_t *out,
              size_t capacity) {
    if (!out || capacity < maxFrame)
      return 0;
    const auto *m = pending(box, now, owner);
    if (!m)
      return 0;
    cancel();
    const unsigned n = strlen(m->body);
    memcpy(out, m->node, 8);
    for (unsigned i = 0; i < 4; i++)
      out[8 + i] = uint8_t(m->timestamp >> (8 * i));
    out[12] = n;
    memcpy(out + 13, m->body, n);
    return 13 + n;
  }
};
} // namespace handheld
