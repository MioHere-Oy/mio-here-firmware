#include "ReportSelection.h"
#include <assert.h>
#include <stdio.h>
using namespace handheld;
int main(int argc, char **argv) {
  Inbox<2> box;
  ReportSelection selection;
  uint8_t out[133]{};
  auto &m = box.push();
  auto id = m.serial;
  m.timestamp = 1796000000;
  for (int i = 0; i < 8; i++)
    m.node[i] = i;
  const char text[] = "Helsinki äö";
  memcpy(m.body, text, sizeof(text));
  assert(!selection.allow(box, id, 0, false));
  m.privateChat = true;
  assert(!selection.allow(box, id, 0, true));
  m.privateChat = false;
  m.state = Message::Queued;
  assert(!selection.allow(box, id, 0, true));
  m.state = Message::Received;
  assert(selection.allow(box, id, 0, true));
  assert(!selection.take(box, 1, false, out, 133));
  assert(!selection.take(box, 2, true, out, 133));
  assert(selection.allow(box, id, 0, true));
  assert(!selection.take(box, 60000, true, out, 133));
  assert(selection.allow(box, id, 0, true));
  selection.cancel();
  assert(!selection.take(box, 2, true, out, 133));
  assert(selection.allow(box, id, 0xfffffff0, true));
  box.push();
  auto n = selection.take(box, 1, true, out, 133);
  assert(n == 12 + sizeof(text) && out[12] == sizeof(text) - 1);
  assert(!memcmp(out + 13, text, sizeof(text) - 1));
  assert(!selection.take(box, 2, true, out, 133));
  if (argc == 2) {
    FILE *file = fopen(argv[1], "wb");
    assert(file);
    uint8_t header[] = {240, 77, 72, 1, 13, 0};
    assert(fwrite(header, 1, 6, file) == 6 && fwrite(out, 1, n, file) == n);
    fclose(file);
  }
  assert(selection.allow(box, id, 0, true));
  box.push();
  assert(!selection.take(box, 4, true, out, 133));
  auto &full = box.push();
  full.timestamp = 1;
  memset(full.body, 'a', 121);
  assert(!selection.allow(box, full.serial, 0, true));
  full.body[120] = 0;
  assert(selection.allow(box, full.serial, 0, true));
  assert(!selection.take(box, 1, true, out, 132));
  assert(selection.take(box, 2, true, out, 133) == 133);
  assert(out[12] == 120 && out[132] == 'a');
}
