#include "Avatars.h"
namespace handheld {
namespace {
#include "AvatarData.inc"
static_assert(sizeof(pictureIndex) / sizeof(*pictureIndex) == avatarCount);
static_assert(sizeof(tokensIndex) / sizeof(*tokensIndex) == avatarCount);
static_assert(sizeof(packedNamesIndex) / sizeof(*packedNamesIndex) ==
              (2 * avatarCount + 7) / 8);
} // namespace
const uint8_t *avatarPicture(unsigned id) {
  return pictures[pictureIndex[id < avatarCount ? id : 0]];
}
void avatarName(unsigned id, bool fi, AvatarName &out) {
  unsigned slot = (id < avatarCount ? id : 0) + (fi ? avatarCount : 0);
  auto p = packedNames + packedNamesIndex[slot / 8];
  for (unsigned skip = slot % 8; skip; --skip)
    while (*p++) {
    }
  uint8_t stack[16];
  unsigned used = 0, n = 0;
  while ((*p || used) && n + 1 < sizeof(out)) {
    unsigned token = used ? stack[--used] : *p++;
    if (token < sizeof(nameAlphabet)) {
      out[n++] = char(nameAlphabet[token]);
    } else {
      unsigned at = (token - sizeof(nameAlphabet)) * 2;
      if (at + 1 >= sizeof(namePairs) || used + 2 > sizeof(stack))
        break;
      stack[used++] = namePairs[at + 1];
      stack[used++] = namePairs[at];
    }
  }
  out[n] = 0;
}
const char *emojiToken(unsigned id) {
  return id < avatarCount
             ? reinterpret_cast<const char *>(tokens + tokensIndex[id])
             : "";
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
      if (uint8_t(emojiToken(ordered[mid])[pos]) < byte)
        lo = mid + 1;
      else
        hi = mid;
    }
    first = lo;
    hi = last;
    while (lo < hi) {
      unsigned mid = (lo + hi) / 2;
      if (uint8_t(emojiToken(ordered[mid])[pos]) <= byte)
        lo = mid + 1;
      else
        hi = mid;
    }
    last = lo;
    if (first < last && !emojiToken(ordered[first])[pos + 1])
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
