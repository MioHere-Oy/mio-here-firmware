#include "Avatars.h"
#include "MessageLayout.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
using namespace handheld;
int main(int argc, char **argv) {
  char rows[3][rowBytes]{};
  assert(conversationPages(
             "abcdefghijklmnopqrstabcdefghijklmnopqrstabcdefghijklmnopqrstxyz",
             1, rows) == 2);
  assert(!strcmp(rows[0], "xyz"));
  assert(conversationPages("äää\nA\nB\nC", 0, rows) == 2);
  assert(!strcmp(rows[0], "äää") && !strcmp(rows[1], "A") &&
         !strcmp(rows[2], "B"));
  assert(conversationPages("abcdefghijklmnopqrst äöå", 0, rows) == 1);
  assert(!strcmp(rows[1], "äöå"));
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
  assert(edit.insertEmoji(7, Editor::directBytes));
  for (unsigned i = 0; i < 9; ++i)
    assert(edit.insertEmoji(7, Editor::directBytes));
  assert(edit.length() == 160 && !edit.insertEmoji(7, Editor::directBytes));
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
  AvatarName en, fi;
  avatarName(7, false, en);
  avatarName(7, true, fi);
  assert(!strcmp(en, "frog") && !strcmp(fi, "sammakko"));
  assert(avatarPicture(avatarCount) == avatarPicture(0));
  FILE *baseline = argc == 2 ? fopen(argv[1], "rb") : nullptr;
  assert(argc == 1 || baseline);
  for (unsigned i = 0; i < avatarCount; ++i) {
    avatarName(i, false, en);
    avatarName(i, true, fi);
    if (i)
      assert(emojiAt(emojiToken(i)) == i);
    bool any = false;
    for (unsigned j = 0; j < 32; ++j) {
      unsigned byte = avatarPicture(i)[j];
      any |= byte != 0;
      if (baseline)
        assert(fgetc(baseline) == int(byte));
    }
    assert(any && *en && *fi);
    const char *names[] = {en, fi};
    for (const char *label : names) {
      assert(glyphs(label) <= 63);
      unsigned displayed = 0;
      for (unsigned line = 0; line < 3; ++line) {
        char out[rowBytes];
        slice(out, label, line * 21, 21);
        displayed += glyphs(out);
      }
      assert(displayed == glyphs(label));
    }
    const char *strings[] = {en, fi, emojiToken(i)};
    if (baseline)
      for (auto p : strings) {
        do {
          assert(fgetc(baseline) == int(uint8_t(*p)));
        } while (*p++);
      }
  }
  if (baseline) {
    assert(fgetc(baseline) == EOF);
    fclose(baseline);
  }
}
