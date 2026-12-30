#include "MapSheet.h"
#include <assert.h>
#include <stdio.h>
using namespace handheld;
static int load(MapSheet &map, uint8_t *data, unsigned n) {
  unsigned pos = 0;
  while (pos < n) {
    unsigned bytes = n - pos < 160 ? n - pos : 160;
    uint8_t frame[163] = {uint8_t(pos), uint8_t(pos >> 8),
                          uint8_t(pos + bytes == n)};
    memcpy(frame + 3, data + pos, bytes);
    int result = map.write(frame, bytes + 3, 100, 1);
    if (result < 0)
      return -1;
    pos += bytes;
    assert(result == int(pos));
  }
  return pos;
}
int main(int argc, char **argv) {
  MapSheet sheet;
  uint8_t data[MapSheet::capacity + 1]{};
  unsigned n = MapSheet::places + 24 + 16;
  data[0] = 1;
  data[1] = 27;
  data[2] = 9;
  data[3] = 161;
  data[4] = 4;
  data[5] = 1;
  data[6] = 1;
  data[MapSheet::places + 2] = 'X';
  uint8_t hash[32];
  ihere::security::Sha256::digest(data, n - 16, hash);
  memcpy(data + n - 16, hash, 16);
  if (argc > 1) {
    auto f = fopen(argv[1], "rb");
    assert(f);
    n = fread(data, 1, sizeof(data), f);
    fclose(f);
    assert(n <= MapSheet::capacity && n > MapSheet::places);
  }
  assert(load(sheet, data, n) == int(n));
  assert(sheet.loaded() && sheet.count() > 0 && sheet.place(0) &&
         !sheet.place(sheet.count()));
  int x, y;
  assert(sheet.project(60.17, 24.94, x, y));
  printf("%u bytes, %u POIs, Helsinki %d,%d\n", n, sheet.count(), x, y);
  assert(!sheet.project(0, 0, x, y));
  assert(!sheet.pixel(-1, 2) && !sheet.pixel(256, 0));
  auto old = sheet.count();
  data[6] ^= 1;
  assert(load(sheet, data, n) < 0 && sheet.count() == old);
  uint8_t first[] = {0, 0, 0, 1}, second[] = {1, 0, 0, 3};
  assert(sheet.write(second, 4, 200, 1) < 0);
  assert(sheet.write(first, 4, 200, 1) == 1);
  assert(sheet.write(second, 4, 201, 2) < 0);
  assert(sheet.write(first, 4, 202, 2) == 1);
  assert(sheet.write(second, 4, 15202, 2) < 0);
  assert(sheet.write(first, 4, 15203, 2) == 1);
  sheet.expire(15204, 2, false);
  assert(sheet.write(second, 4, 15205, 2) < 0 && sheet.count() == old);
  sheet.clear();
  assert(!sheet.loaded() && !sheet.place(0) && !sheet.pixel(0, 0));
}
