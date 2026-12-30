#include "RadioStatus.h"
#include <assert.h>
using namespace handheld;
using R = RadioStatus;
int main() {
  uint8_t raw[R::statusBytes]{};
  assert(R::decode(nullptr, sizeof raw) == R::Unknown);
  assert(R::decode(raw, sizeof raw - 1) == R::Unknown);
  assert(R::decode(raw, sizeof raw) == R::Recovery);
  raw[0] = 1;
  assert(R::decode(raw, sizeof raw) == R::Time);
  raw[0] = 2;
  assert(R::decode(raw, sizeof raw) == R::Unknown);
  raw[1] = 1;
  assert(R::decode(raw, sizeof raw) == R::Ready);
  raw[0] = 3;
  assert(R::decode(raw, sizeof raw) == R::Dates);
  raw[0] = 4;
  assert(R::decode(raw, sizeof raw) == R::Unknown);
  raw[0] = 2;
  raw[1] = 2;
  assert(R::decode(raw, sizeof raw) == R::Unknown);
  for (unsigned mask = 0; mask < 64; ++mask) {
    Link link = {bool(mask & 1), bool(mask & 2),  bool(mask & 4),
                 bool(mask & 8), bool(mask & 16), bool(mask & 32)};
    auto g = R::bluetooth(link);
    if (!strcmp(g.title, "Pairing open"))
      assert(link.storage && !link.owner && link.window && link.advertising &&
             !link.linked && !link.connected);
    if (!link.storage)
      assert(!strcmp(g.title, "Pairing data error"));
    View view;
    view.finnish = true;
    R::display(view, "Bluetooth", g);
    for (auto &row : view.rows)
      assert(glyphs(row) <= 21);
  }
  assert(!strcmp(R::bluetooth({true, false, true, true, false, false}).title,
                 "Pairing open"));
  assert(!strcmp(R::bluetooth({true, true, false, true, false, false}).title,
                 "Phone paired"));
  for (unsigned i = 0; i <= R::Dates; ++i) {
    auto g = R::access(R::Access(i));
    View view;
    view.finnish = true;
    R::display(view, "Authorization", g);
    assert(strcmp(view.rows[1], g.title));
    assert(!strcmp(view.rows[1], translate(true, g.title)));
  }
}
