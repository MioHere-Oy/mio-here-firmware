#pragma once
#include "Input.h"
#include "MioHereEmojiCatalog.h"
namespace handheld {
constexpr unsigned avatarCount = MIOHERE_NODE_AVATAR_COUNT;
const uint8_t *avatarPicture(unsigned id);
using AvatarName = char[64];
void avatarName(unsigned id, bool fi, AvatarName &out);
const char *emojiToken(unsigned id);
unsigned emojiAt(const char *text);
struct AvatarPicker {
  unsigned id = 0;
  bool typing = false;
  void select(Key k);
};
} // namespace handheld
