#pragma once
#include "Avatars.h"
namespace handheld {
// Two 16-pixel lines per mixed page. Coordinates and the caret use byte
// offsets so no editing operation can land inside a joined emoji.
struct MessageLayout {
  unsigned pages = 1, caretPage = 0;
  bool mixed = false;
  template <class Draw>
  MessageLayout(const char *text, unsigned cursor, unsigned requested,
                Draw draw) {
    unsigned x = 0, line = 0;
    for (unsigned pos = 0;;) {
      bool caret = pos == cursor;
      if (!text[pos] && !caret)
        break;
      unsigned id = caret ? 0 : emojiAt(text + pos);
      unsigned width = id ? 16 : 6;
      unsigned bytes = caret ? 0
                       : id  ? strlen(emojiToken(id))
                             : advance(text + pos);
      if (x + width > 120) {
        x = 0;
        ++line;
      }
      if (caret)
        caretPage = line / 2;
      if (id)
        mixed = true;
      if (line / 2 == requested) {
        char latin[rowBytes]{};
        if (caret)
          latin[0] = '_';
        else if (!id)
          slice(latin, text + pos, 0, 1);
        draw(x, line % 2, id, latin);
      }
      x += width;
      if (caret)
        cursor = ~0u;
      else
        pos += bytes;
    }
    pages = 1 + line / 2;
  }
  MessageLayout(const char *text, unsigned cursor = ~0u)
      : MessageLayout(text, cursor, ~0u,
                      [](unsigned, unsigned, unsigned, const char *) {}) {}
};
// One wrapping policy for navigation and rendering. Input is never modified.
inline unsigned conversationPages(const char *text, unsigned requested = ~0u,
                                  char (*rows)[rowBytes] = nullptr) {
  MessageLayout layout(text);
  if (layout.mixed)
    return layout.pages;
  unsigned line = 0;
  while (*text) {
    const char *end = text, *space = nullptr;
    unsigned width = 0, breakWidth = 0;
    while (*end && *end != '\n' && width < 20) {
      if (*end == ' ' && width) {
        space = end;
        breakWidth = width;
      }
      end += advance(end);
      ++width;
    }
    if (*end && *end != '\n' && *end != ' ' && space) {
      end = space;
      width = breakWidth;
    }
    if (rows && line / 3 == requested)
      slice(rows[line % 3], text, 0, width);
    ++line;
    text = end;
    if (*text == '\n' || *text == ' ')
      ++text;
  }
  return line ? (line + 2) / 3 : 1;
}
} // namespace handheld
