#include "Avatars.h"
#include "MessageLayout.h"
#include <assert.h>
#include <string.h>
using namespace handheld;
int main() {
  Editor edit;
  assert(edit.insertEmoji(1849));
  assert(emojiAt(edit.text()) == 1849);
  edit.edit(Key::Left, 1);
  assert(edit.cursor() == 0);
  edit.edit(Key::Right, 2);
  assert(edit.cursor() == edit.length());
  edit.edit(Key::Del, 3);
  assert(!edit.length());
  for (int i = 0; i < 15; ++i)
    assert(edit.insertEmoji(7));
  MessageLayout layout(edit.text(), edit.cursor());
  assert(layout.mixed && layout.pages == 2 && layout.caretPage == 1);
  unsigned shown = 0;
  MessageLayout page(edit.text(), ~0u, 1,
                     [&](unsigned x, unsigned row, unsigned id, const char *) {
                       assert(x + 16 <= 126 && row < 2 && id == 7);
                       ++shown;
                     });
  assert(shown == 1);
  while (edit.insertEmoji(7)) {
  }
  assert(edit.length() == 120 && !edit.insertEmoji(1));
  AvatarPicker picker;
  picker.select(Key::Left);
  assert(picker.id == 1849);
  picker.select(Key::Right);
  assert(picker.id == 0);
  picker.select(Key::D1);
  picker.select(Key::D8);
  picker.select(Key::D4);
  picker.select(Key::D9);
  assert(picker.id == 1849);
  picker.select(Key::Del);
  assert(picker.id == 184);
  picker.select(Key::Hash);
  assert(picker.id == 195);
  picker.select(Key::Star);
  assert(picker.id == 33);
  assert(!strcmp(avatarName(7, false), "frog"));
  assert(!strcmp(avatarName(7, true), "sammakko"));
  assert(avatarPicture(avatarCount) == avatarPicture(0));
  for (unsigned i = 0; i < avatarCount; i++) {
    if (i)
      assert(emojiAt(emojiToken(i)) == i);
    bool any = false;
    for (unsigned b = 0; b < 32; ++b)
      any |= avatarPicture(i)[b] != 0;
    assert(any && *avatarName(i, false) && *avatarName(i, true));
  }
}
