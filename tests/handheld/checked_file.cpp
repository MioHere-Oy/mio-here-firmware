// Link the pinned Adafruit LittleFS C implementation. Capture the medium
// after every logical erase/program and independently mount each snapshot.
#include "CheckedFile.h"
#include "StoredOptions.h"
#include "lfs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
extern "C" void *pvPortMalloc(size_t n) { return malloc(n); }
extern "C" void vPortFree(void *p) { free(p); }
using namespace handheld;
constexpr unsigned sector = 128;
constexpr unsigned maximum = 0x19000;
static uint8_t disk[maximum], snapshots[300][maximum];
static unsigned captures = 0;
static bool recording = false;
static void snapshot() {
  if (!recording)
    return;
  assert(captures < 300);
  memcpy(snapshots[captures++], disk, sizeof(disk));
}
static uint8_t *address(const lfs_config *c, unsigned block, unsigned off,
                        unsigned n) {
  assert(block < c->block_count && off + n <= sector);
  return static_cast<uint8_t *>(c->context) + block * sector + off;
}
static int readBlock(const lfs_config *c, unsigned b, unsigned off, void *out,
                     unsigned n) {
  memcpy(out, address(c, b, off, n), n);
  return 0;
}
static int program(const lfs_config *c, unsigned b, unsigned off,
                   const void *in, unsigned n) {
  memcpy(address(c, b, off, n), in, n);
  snapshot();
  return 0;
}
static int erase(const lfs_config *c, unsigned b) {
  memset(address(c, b, 0, sector), 255, sector);
  snapshot();
  return 0;
}
static int syncBlock(const lfs_config *) { return 0; }
struct File {
  lfs_t *fs;
  lfs_file_t f{};
  bool valid;
  File(lfs_t *fs, const char *path, int mode)
      : fs(fs), valid(lfs_file_open(fs, &f, path, mode) == 0) {
    if (valid && mode != LFS_O_RDONLY)
      lfs_file_seek(fs, &f, 0, LFS_SEEK_END);
  }
  File(const File &) = delete;
  explicit operator bool() const { return valid; }
  size_t size() { return lfs_file_size(fs, &f); }
  size_t write(const uint8_t *p, size_t n) {
    return lfs_file_write(fs, &f, p, n);
  }
  size_t read(uint8_t *p, size_t n) { return lfs_file_read(fs, &f, p, n); }
  void flush() { lfs_file_sync(fs, &f); }
  void close() { lfs_file_close(fs, &f); }
};
constexpr int rd = LFS_O_RDONLY, wr = LFS_O_RDWR | LFS_O_CREAT;
struct Storage {
  lfs_config cfg{};
  lfs_t fs{};
  bool rejectRename = false;
  Storage(uint8_t *medium, unsigned bytes, bool format) {
    cfg.context = medium;
    cfg.read = readBlock;
    cfg.prog = program;
    cfg.erase = erase;
    cfg.sync = syncBlock;
    cfg.read_size = cfg.prog_size = cfg.block_size = sector;
    cfg.block_count = bytes / sector;
    cfg.lookahead = 128;
    if (format)
      assert(lfs_format(&fs, &cfg) == 0);
    assert(lfs_mount(&fs, &cfg) == 0);
  }
  ~Storage() { assert(lfs_unmount(&fs) == 0); }
  bool exists(const char *path) {
    lfs_info info{};
    return !lfs_stat(&fs, path, &info);
  }
  bool remove(const char *path) { return !lfs_remove(&fs, path); }
  File open(const char *path, int mode) { return File(&fs, path, mode); }
  bool rename(const char *from, const char *to) {
    return !rejectRename && !lfs_rename(&fs, from, to);
  }
  void verify(const char *path, const uint8_t *a, const uint8_t *b,
              unsigned n) {
    auto f = open(path, rd);
    uint8_t bytes[sizeof(StoredOptions)]{};
    assert(f && n <= sizeof(bytes) && f.size() == n && f.read(bytes, n) == n);
    assert(!memcmp(bytes, a, n) || !memcmp(bytes, b, n));
    f.close();
    auto other = open("/unrelated", rd);
    assert(other && other.read(bytes, 4) == 4 && !memcmp(bytes, "keep", 4));
    other.close();
  }
};
struct Channel {
  char name[32];
  struct {
    uint8_t secret[32];
  } channel;
};
struct Radio {
  Channel slots[40]{};
  bool getChannel(unsigned i, Channel &c) {
    if (i >= 40)
      return false;
    c = slots[i];
    return true;
  }
  bool setChannel(unsigned i, const Channel &c) {
    if (i >= 40)
      return false;
    slots[i] = c;
    return true;
  }
};
static void exercise(bool channels) {
  unsigned capacity = channels ? maximum : 7 * 4096;
  const char *path = channels ? "/channels2" : "/t9.ui";
  const char *tmp = channels ? "/t9ch.tmp" : "/t9.tmp";
  Storage fs(disk, capacity, true);
  auto other = fs.open("/unrelated", wr);
  assert(other && other.write((const uint8_t *)"keep", 4) == 4);
  other.close();
  unsigned length = channels ? 40 * 68 : sizeof(StoredOptions);
  Radio radio;
  auto save = [&](uint8_t value) {
    if (channels) {
      Channel next{};
      next.name[0] = value;
      next.channel.secret[31] = value;
      return updateSlot<40>(radio, 39, next, [&](size_t size, auto source) {
        return writeChecked(fs, tmp, path, rd, wr, size, source);
      });
    }
    return writeChecked(fs, tmp, path, rd, wr, length,
                        [&](size_t off, uint8_t *out, size_t cap) {
                          size_t n = length - off;
                          if (n > cap)
                            n = cap;
                          memset(out, value, n);
                          return n;
                        });
  };
  assert(save(1));
  auto stale = fs.open(tmp, wr);
  assert(stale && stale.write((const uint8_t *)"bad", 3) == 3);
  stale.close();
  uint8_t old[sizeof(StoredOptions)]{}, next[sizeof(StoredOptions)]{};
  if (channels) {
    old[39 * 68 + 4] = old[39 * 68 + 67] = 1;
    next[39 * 68 + 4] = next[39 * 68 + 67] = 2;
  } else {
    memset(old, 1, length);
    memset(next, 2, length);
  }
  captures = 0;
  recording = true;
  assert(save(2));
  recording = false;
  fs.verify(path, next, next, length);
  assert(captures > 0);
  for (unsigned i = 0; i < captures; ++i) {
    Storage restored(snapshots[i], capacity, false);
    restored.verify(path, old, next, length);
  }
  fs.rejectRename = true;
  assert(!save(3));
  fs.rejectRename = false;
  fs.verify(path, next, next, length);
  auto fill = fs.open("/full", wr);
  assert(fill);
  uint8_t bytes[512]{};
  while (fill.write(bytes, sizeof(bytes)) == sizeof(bytes))
    fill.flush();
  fill.close();
  assert(!save(4));
  if (channels)
    assert(radio.slots[39].name[0] == 2);
  fs.verify(path, next, next, length);
  assert(fs.remove("/full"));
  assert(save(2));
  printf("%s %u bytes, %u interruption points, rename failure and storage full "
         "passed\n",
         path, length, captures);
}
int main() {
  exercise(false);
  exercise(true);
}
