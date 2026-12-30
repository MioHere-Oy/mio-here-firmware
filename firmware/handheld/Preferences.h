#pragma once
#include <stdint.h>
#include <string.h>

namespace handheld {
// Consent is associated with a Tag name, never a reusable radio slot.
struct Preferences {
  char advertised[4][17]{};
  uint8_t blocked[32][8]{};
  uint8_t blockedCount = 0;
  bool shares(const char *tag) const {
    if (!tag[0])
      return false;
    for (const auto &name : advertised)
      if (!strcmp(tag, name))
        return true;
    return false;
  }
  bool toggleShare(const char *tag) {
    if (!tag[0] || strlen(tag) > 16)
      return false;
    if (shares(tag)) {
      for (auto &name : advertised)
        if (!strcmp(name, tag))
          memset(name, 0, sizeof(name));
      return true;
    }
    for (auto &name : advertised)
      if (!name[0]) {
        memcpy(name, tag, strlen(tag) + 1);
        return true;
      }
    return false;
  }
  template <class Save> bool commitShare(const char *tag, Save save) {
    const auto before = *this;
    if (!toggleShare(tag))
      return false;
    if (save())
      return true;
    *this = before;
    return false;
  }
  bool ignores(const uint8_t *id) const {
    for (unsigned i = 0; i < blockedCount; ++i)
      if (!memcmp(blocked[i], id, 8))
        return true;
    return false;
  }
  bool toggleIgnore(const uint8_t *id) {
    for (unsigned i = 0; i < blockedCount; ++i)
      if (!memcmp(blocked[i], id, 8)) {
        --blockedCount;
        if (i != blockedCount)
          memcpy(blocked[i], blocked[blockedCount], 8);
        memset(blocked[blockedCount], 0, 8);
        return true;
      }
    if (blockedCount == 32)
      return false;
    memcpy(blocked[blockedCount++], id, 8);
    return true;
  }
};
} // namespace handheld
