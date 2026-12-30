// Extract the real Helsinki RGB565 tiles for the App's two keyboard zooms.
#include "tmap/reader.h"
#include <assert.h>
#include <stdio.h>

class FixtureFile final : public tmap::RandomAccessFile {
  FILE *file;
  long length;

public:
  explicit FixtureFile(const char *path) : file(fopen(path, "rb")) {
    assert(file && fseek(file, 0, SEEK_END) == 0);
    length = ftell(file);
    assert(length > 0);
  }
  ~FixtureFile() override { fclose(file); }
  uint64_t size() const override { return length; }
  tmap::Status readAt(uint64_t offset, uint8_t *out, size_t n) override {
    if (offset > size() || n > size() - offset ||
        fseek(file, long(offset), SEEK_SET) != 0)
      return tmap::Status::IoError;
    return fread(out, 1, n, file) == n ? tmap::Status::Ok
                                       : tmap::Status::IoError;
  }
};
int main(int argc, char **argv) {
  assert(argc == 3);
  FixtureFile file(argv[1]);
  static tmap::Workspace workspace{};
  tmap::Reader reader(workspace);
  assert(reader.open(file) == tmap::Status::Ok);
  const bool detail = argv[2][0] == '1';
  const int z = detail ? 14 : 12, x = detail ? 9326 : 2331,
            y = detail ? 4741 : 1185;
  for (int i = 0; i < 4; ++i) {
    tmap::Tile tile{};
    assert(reader.lookupTile(1, z, x + i % 2, y + i / 2, tile) ==
           tmap::Status::Ok);
    static uint8_t raw[256 * 256 * 2];
    assert(tile.codec == 1 && tile.bytes == sizeof(raw));
    assert(reader.readTile(tile, raw, sizeof(raw)) == tmap::Status::Ok);
    char name[24];
    snprintf(name, sizeof(name), "map%d.raw", i);
    FILE *out = fopen(name, "wb");
    assert(out && fwrite(raw, 1, sizeof(raw), out) == sizeof(raw));
    fclose(out);
  }
  FILE *places = fopen("pois.tsv", "wb");
  assert(places);
  auto visit = [](void *ctx, const tmap::Poi &p) {
    assert(fprintf(static_cast<FILE *>(ctx), "%u\t%d\t%d\t%s\n",
                   unsigned(p.row), p.latitude, p.longitude, p.name) > 0);
    return true;
  };
  assert(reader.queryBounds({248200000, 601000000, 251000000, 602700000}, visit,
                            places) == tmap::Status::Ok);
  fclose(places);
}
