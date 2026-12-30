#include "Input.h"
#include "Avatars.h"
namespace handheld {
bool Editor::insertEmoji(unsigned id, unsigned limit) {
  const char *token = emojiToken(id);
  unsigned bytes = strlen(token);
  if (!bytes || length_ + bytes > limit || length_ + bytes >= sizeof(value_))
    return false;
  pending_ = Key::None;
  memmove(value_ + cursor_ + bytes, value_ + cursor_, length_ - cursor_ + 1);
  memcpy(value_ + cursor_, token, bytes);
  cursor_ += bytes;
  length_ += bytes;
  return true;
}
static unsigned unit(const char *s) {
  unsigned icon = emojiAt(s);
  return icon ? strlen(emojiToken(icon)) : advance(s);
}
bool Editor::edit(Key key, uint32_t now, unsigned limit, bool finnish) {
  static const char *const letters[] = {" 0",   ".,?!1", "abc2",  "def3",
                                        "ghi4", "jkl5",  "mno6",  "pqrs7",
                                        "tuv8", "wxyz9", "-_@:/+"};
  if (key == Key::Hash) {
    pending_ = Key::None;
    mode_ = (mode_ + 1) % 3;
    return true;
  }
  if (key == Key::Left || key == Key::Right || key == Key::Del) {
    pending_ = Key::None;
    unsigned start = 0;
    for (unsigned i = 0; i < cursor_;) {
      start = i;
      i += unit(value_ + i);
    }
    if (key == Key::Left)
      cursor_ = start;
    if (key == Key::Right && cursor_ < length_)
      cursor_ += unit(value_ + cursor_);
    if (key == Key::Del && cursor_) {
      memmove(value_ + start, value_ + cursor_, length_ - cursor_ + 1);
      length_ -= cursor_ - start;
      cursor_ = start;
    }
    return true;
  }
  if (key < Key::D0 || key > Key::Star)
    return false;
  unsigned digit = unsigned(key) - unsigned(Key::D0);
  const char *options = letters[digit];
  const bool numeric = mode_ == 2 && digit < 10;
  if (finnish && digit == 2)
    options = mode_ == 1 ? "ABCÄÅ2" : "abcäå2";
  if (finnish && digit == 6)
    options = mode_ == 1 ? "MNOÖ6" : "mnoö6";
  bool replace = !numeric && key == pending_ && uint32_t(now - last_) < 750;
  unsigned nextCycle = replace ? (cycle_ + 1) % glyphs(options) : 0;
  for (unsigned i = 0; i < nextCycle; ++i)
    options += advance(options);
  unsigned bytes = numeric ? 1 : advance(options);
  unsigned start = cursor_;
  if (replace) {
    --start;
    while (start && (value_[start] & 0xc0) == 0x80)
      --start;
  }
  unsigned result = length_ - (cursor_ - start) + bytes;
  if (result > limit || result >= sizeof(value_))
    return false;
  memmove(value_ + start + bytes, value_ + cursor_, length_ - cursor_ + 1);
  if (numeric)
    value_[start] = char('0' + digit);
  else
    memcpy(value_ + start, options, bytes);
  if (mode_ == 1 && value_[start] >= 'a' && value_[start] <= 'z')
    value_[start] -= 'a' - 'A';
  cursor_ = start + bytes;
  length_ = result;
  cycle_ = nextCycle;
  last_ = now;
  pending_ = key;
  return true;
}
} // namespace handheld
