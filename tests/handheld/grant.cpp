// Consume the public vector emitted by the App subscription material test.
#include "Feeds.h"
#include "ihere/security/sha256_hmac.hpp"
#include <assert.h>
#include <initializer_list>
#include <stdio.h>
#include <stdlib.h>
extern "C" {
#include "ihere/security/tweetnacl/tweetnacl.h"
void randombytes(unsigned char *, unsigned long long) { abort(); }
}
using namespace handheld;
bool verify(const uint8_t *root, const uint8_t *msg, size_t len,
            const uint8_t *signature) {
  uint8_t signedMessage[256]{}, opened[256]{};
  assert(len + 64 <= sizeof(signedMessage));
  memcpy(signedMessage, signature, 64);
  memcpy(signedMessage + 64, msg, len);
  unsigned long long size = 0;
  return crypto_sign_open(opened, &size, signedMessage, len + 64, root) == 0 &&
         size == len && !memcmp(opened, msg, len);
}
int main(int argc, char **argv) {
  assert(argc == 2);
  FILE *file = fopen(argv[1], "rb");
  assert(file);
  uint8_t frame[400]{};
  size_t n = fread(frame, 1, sizeof(frame), file);
  fclose(file);
  assert(n > 150 && n < sizeof(frame) && !memcmp(frame, "\xf0MH\x01\x0c", 5));
  uint8_t *data = frame + 5;
  unsigned size = 145 + data[144];
  assert(n >= 5 + size + 94);
  auto start = Grant::read(data + 64), end = Grant::read(data + 68);
  Grant grant;
  assert(grant.parse(data, size, start, verify));
  assert(!grant.parse(data, size - 1, start, verify));
  assert(!grant.parse(data, size, end + 1, verify));
  for (unsigned offset : {0u, 32u, 64u, 68u, 72u, 135u}) {
    data[offset] ^= 1;
    assert(!grant.parse(data, size, start, verify));
    data[offset] ^= 1;
  }
  Feeds feeds;
  feeds.count = 1;
  feeds.sources[0].grant = grant;
  memcpy(feeds.sources[0].key, data + 32, 32);
  auto announcement = frame + 5 + size;
  auto length = n - 5 - size;
  auto check = [](const uint8_t *key, const uint8_t *id, const uint8_t *bytes,
                  size_t len, const uint8_t *sig) {
    uint8_t hash[32];
    ihere::security::Sha256::digest(key, 32, hash);
    return !memcmp(id, hash, 16) && verify(key, bytes, len, sig);
  };
  auto now = Grant::read(announcement + 20);
  assert(!feeds.accept(announcement, length, end + 1, check));
  announcement[29] ^= 1;
  assert(!feeds.accept(announcement, length, now, check));
  announcement[29] ^= 1;
  assert(feeds.accept(announcement, length, now, check));
  assert(!strcmp(feeds.sources[0].news.at(0).text, "Subscribed update"));
  assert(!feeds.accept(announcement, length, now, check));
  puts("App grant and bulletin validated; rejected tamper, truncation, expiry "
       "and replay.");
}
