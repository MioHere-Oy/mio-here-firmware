#include "Avatars.h"
namespace handheld {
namespace {
#include "AvatarData.inc"
static_assert(sizeof(pictures) / sizeof(*pictures) == avatarCount);
static_assert(sizeof(english) / sizeof(*english) == avatarCount);
static_assert(sizeof(finnishNames) / sizeof(*finnishNames) == avatarCount);
} // namespace
const uint8_t *avatarPicture(unsigned id) {
  return pictures[id < avatarCount ? id : 0];
}
const char *avatarName(unsigned id, bool fi) {
  return (fi ? finnishNames : english)[id < avatarCount ? id : 0];
}
const char *emojiToken(unsigned id) {
  return id < avatarCount ? tokens[id] : "";
}
unsigned emojiAt(const char *text) {
  if (!*text)
    return 0;
  unsigned first = 0, last = avatarCount - 1, result = 0;
  // Narrow the sorted UTF-8 range by byte. Keep the longest complete match
  // so flags, variation selectors and joined sequences stay together.
  for (unsigned pos = 0; text[pos] && first < last; ++pos) {
    unsigned byte = uint8_t(text[pos]);
    unsigned lo = first, hi = last;
    while (lo < hi) {
      unsigned mid = (lo + hi) / 2;
      if (uint8_t(tokens[ordered[mid]][pos]) < byte)
        lo = mid + 1;
      else
        hi = mid;
    }
    first = lo;
    hi = last;
    while (lo < hi) {
      unsigned mid = (lo + hi) / 2;
      if (uint8_t(tokens[ordered[mid]][pos]) <= byte)
        lo = mid + 1;
      else
        hi = mid;
    }
    last = lo;
    if (first < last && !tokens[ordered[first]][pos + 1])
      result = ordered[first++];
  }
  return result;
}
void AvatarPicker::select(Key k) {
  if (k >= Key::D0 && k <= Key::D9) {
    unsigned digit = unsigned(k) - unsigned(Key::D0);
    unsigned candidate = (typing ? id * 10 : 0) + digit;
    if (candidate < avatarCount)
      id = candidate;
    typing = true;
    return;
  }
  if (k == Key::Del) {
    id = typing ? id / 10 : 0;
    return;
  }
  typing = false;
  int delta = k == Key::Left    ? -1
              : k == Key::Right ? 1
              : k == Key::Down  ? 5
              : k == Key::Up    ? -5
                                : 0;
  if (k == Key::Hash) {
    for (unsigned g : groups)
      if (g > id) {
        id = g;
        return;
      }
    id = 0;
  } else if (k == Key::Star) {
    unsigned prior = groups[sizeof(groups) / sizeof(*groups) - 1];
    for (unsigned g : groups) {
      if (g >= id)
        break;
      prior = g;
    }
    id = prior;
  } else
    id = (int(id) + delta + int(avatarCount)) % int(avatarCount);
}
} // namespace handheld
