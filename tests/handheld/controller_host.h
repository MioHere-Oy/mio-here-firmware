#pragma once
// Host peripherals for the real keyboard controller. Nothing in this file
// is on the device include path. Only synthetic identities and in-memory files.
#include "AreaFix.h"
#include "KeyCheck.h"
#include "LinkStatus.h"
#include "MapSheet.h"
#include "MessageLayout.h"
#include "MioHerePrivateTag.h"
#include "OfflineDirectory.h"
#include "ihere/security/sha256_hmac.hpp"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
constexpr int MAX_GROUP_CHANNELS = 40, MAX_GROUP_DATA_LENGTH = 165,
              MAX_PATH_SIZE = 64;
constexpr int ADV_TYPE_CHAT = 1, OUT_PATH_UNKNOWN = 255, PATH_HASH_SIZE = 1,
              PUB_KEY_SIZE = 32;
constexpr char FIRMWARE_VERSION[] = "MioHere-0.0.0";
static bool authorized = true, connected = false;
static uint32_t nowMs = 0, epoch = 1;
static uint32_t millis() { return nowMs; }
static int constrain(int n, int lo, int hi) {
  return n < lo ? lo : n > hi ? hi : n;
}
static long random(long n) { return n / 2; }
struct Clock {
  uint32_t getCurrentTime() { return 1800000000u + nowMs / 1000; }
} rtc_clock;
struct Board {
  int alerts = 0;
  void notifyMessage() { alerts++; }
  int getBattMilliVolts() { return 4000; }
} board;
struct SHA256 {
  ihere::security::Sha256 inner;
  void reset() { inner = ihere::security::Sha256{}; }
  void update(const void *p, size_t n) { inner.update((const uint8_t *)p, n); }
  void finalize(uint8_t *out, size_t n) {
    uint8_t data[32];
    inner.final(data);
    memcpy(out, data, n);
  }
};
namespace mesh {
struct Identity {
  uint8_t pub_key[32]{};
  bool verify(const uint8_t *, const uint8_t *, size_t) { return false; }
};
} // namespace mesh
struct ContactInfo {
  mesh::Identity id;
  int type, out_path_len;
  char name[32];
};
struct ChannelDetails {
  struct Group {
    uint8_t secret[32];
  } channel;
  char name[32];
};
struct NodePrefs {
  unsigned hops = 64, path_hash_mode = 0;
  float rx_delay_base = 0, tx_delay_factor = .5f, direct_tx_delay_factor = .2f;
  unsigned getFloodMax() const { return hops; }
  void setFloodMax(unsigned n) { hops = n; }
};
struct MyMesh {
  ChannelDetails channels[40]{};
  mesh::Identity self_id;
  ContactInfo peer{};
  NodePrefs config;
  uint8_t frames[16][165]{};
  size_t lengths[16]{};
  unsigned count = 0, dm = 0;
  bool getChannel(unsigned i, ChannelDetails &c) {
    if (i >= 40)
      return false;
    c = channels[i];
    return true;
  }
  bool setChannel(unsigned i, const ChannelDetails &c) {
    if (i >= 40)
      return false;
    channels[i] = c;
    return true;
  }
  bool sendGroupData(const ChannelDetails::Group &, uint8_t *, int, int,
                     uint8_t *p, size_t n) {
    assert(count < 16 && n <= 165);
    memcpy(frames[count], p, n);
    lengths[count++] = n;
    return true;
  }
  ContactInfo *lookupContactByPubKey(const uint8_t *k, int n) {
    return !memcmp(peer.id.pub_key, k, n) ? &peer : nullptr;
  }
  bool addContact(ContactInfo &c) {
    peer = c;
    return true;
  }
  bool sendMessage(ContactInfo &, uint32_t, int, const char *, uint32_t &ack,
                   uint32_t &deadline) {
    ++dm;
    ack = 42;
    deadline = 5000;
    return true;
  }
  NodePrefs *getNodePrefs() { return &config; }
  unsigned getNumSentFlood() { return count; }
  unsigned getNumRecvFlood() { return 0; }
  unsigned getNumSentDirect() { return dm; }
  unsigned getNumRecvDirect() { return 0; }
  unsigned getTotalAirTime() { return 0; }
  unsigned getReceiveAirTime() { return 0; }
  unsigned getRemainingTxBudget() { return 0; }
};
namespace Adafruit_LittleFS_Namespace {
enum Mode { FILE_O_WRITE, FILE_O_READ };
}
struct Disk {
  struct Entry {
    uint8_t bytes[6000];
    size_t length;
    bool exists;
  };
  Entry temp{}, live{};
  bool fail = false;
  Entry &get(const char *path) { return strstr(path, ".tmp") ? temp : live; }
  struct File {
    Entry &e;
    size_t pos;
    explicit operator bool() const { return e.exists; }
    size_t size() { return e.length; }
    size_t write(const uint8_t *p, size_t n) {
      assert(pos + n <= sizeof(e.bytes));
      memcpy(e.bytes + pos, p, n);
      pos += n;
      e.length = pos;
      return n;
    }
    size_t read(uint8_t *p, size_t n) {
      assert(pos + n <= e.length);
      memcpy(p, e.bytes + pos, n);
      pos += n;
      return n;
    }
    void flush() {}
    void close() {}
  };
  File open(const char *name, Adafruit_LittleFS_Namespace::Mode mode) {
    auto &e = get(name);
    if (mode == Adafruit_LittleFS_Namespace::FILE_O_WRITE) {
      e.exists = true;
      return {e, e.length};
    }
    return {e, 0};
  }
  bool remove(const char *path) {
    get(path) = Entry{};
    return true;
  }
  bool exists(const char *path) { return get(path).exists; }
  bool rename(const char *, const char *) {
    if (fail)
      return false;
    live = temp;
    temp = Entry{};
    return true;
  }
} InternalFS;
struct DataStore {
  Disk channels;
  NodePrefs prefs;
  Disk *getSecondaryFS() { return &channels; }
  bool savePrefs(NodePrefs &p) {
    prefs = p;
    return true;
  }
  void loadPrefs(NodePrefs &p) { p = prefs; }
} store;
namespace handheld {
uint32_t elapsedMs() { return millis(); }
uint32_t uptimeSeconds() { return millis() / 1000; }
uint32_t syncAge() { return authorized ? uptimeSeconds() : UINT32_MAX; }
constexpr DirectoryEntry catalog[] = {{}};
constexpr unsigned catalogCount = 0;
Link readLink() {
  return {true, true, false, !connected, connected, connected};
}
uint32_t linkGeneration() { return epoch; }
struct AreaReceiver {
  AreaFix fix;
  void begin(uint8_t n, uint32_t now) { fix.begin(n, now); }
  void poll(uint32_t now) { fix.expire(now); }
  void cancel() { fix.cancel(); }
};
struct Panel {
  bool ok = true, sleeping = false;
  Key next = Key::None;
  char rows[6][rowBytes]{};
  Key poll(uint32_t) {
    auto k = next;
    next = Key::None;
    return ok ? k : Key::None;
  }
  unsigned displayAddress() const { return ok ? 60 : 0; }
  bool available() { return ok; }
  void begin() {}
  bool startup() { return false; }
  void sleep(bool enabled) { sleeping = enabled; }
  bool physicalBack() { return true; }
  bool matrixReady() { return true; }
  void paint(const char text[6][rowBytes], int, unsigned = 0, bool = true) {
    memcpy(rows, text, sizeof(rows));
  }
  void density(const char text[6][rowBytes], const uint8_t (&)[4][20],
               const MapSheet * = nullptr, int = 0, int = 0, unsigned = 0) {
    paint(text, 0);
  }
  void conversation(const char text[6][rowBytes], const char *, unsigned,
                    bool) {
    paint(text, 0);
  }
  void mixedText(const char text[6][rowBytes], const char *, unsigned, unsigned,
                 bool) {
    paint(text, 0);
  }
  void picker(unsigned, bool, const char *) {}
};
} // namespace handheld
static ihere::security::PrivateTagProtocol codec;
extern "C" bool miohere_issuance_ready() { return authorized; }
extern "C" size_t miohere_issuance_status(uint8_t *p, size_t n) {
  assert(n >= 102);
  p[0] = authorized ? 2 : 1;
  p[1] = authorized;
  return 102;
}
extern "C" void miohere_private_transport_key(uint8_t *out) {
  memset(out, 1, 16);
}
extern "C" bool miohere_private_encode(const uint8_t *p, size_t n,
                                       const char *tag, const uint8_t id[8],
                                       uint8_t *out, size_t cap,
                                       size_t *written, uint8_t *,
                                       size_t *previous) {
  static uint8_t fixture[8] = {};
  ++fixture[0];
  *previous = 0;
  return authorized && !memcmp(id, p + 4, 8) &&
         codec.encode(p, n, tag, rtc_clock.getCurrentTime(), fixture, out, cap,
                      *written);
}
