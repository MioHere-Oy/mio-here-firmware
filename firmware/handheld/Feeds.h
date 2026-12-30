#pragma once
#include "Bulletins.h"
#include "Grant.h"
#include <stdint.h>
#include <string.h>
namespace handheld {
struct Feeds {
  struct Source {
    Grant grant;
    uint8_t key[32]{};
    Bulletins news;
  };
  Source sources[8]{};
  unsigned count = 0;
  bool add(const char *hex) {
    if (strlen(hex) != 64 || count >= 8)
      return false;
    Source candidate;
    for (unsigned i = 0; i < 64; ++i) {
      char c = hex[i];
      int v = c >= '0' && c <= '9'   ? c - '0'
              : c >= 'a' && c <= 'f' ? c - 'a' + 10
              : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                     : -1;
      if (v < 0)
        return false;
      candidate.key[i / 2] |= uint8_t(v << (i % 2 ? 0 : 4));
    }
    uint8_t zero[32]{};
    if (!memcmp(zero, candidate.key, 32))
      return false;
    for (unsigned i = 0; i < count; ++i)
      if (!memcmp(candidate.key, sources[i].key, 32))
        return false;
    sources[count++] = candidate;
    return true;
  }
  void remove(unsigned i) {
    if (i >= count)
      return;
    sources[i] = sources[--count];
    sources[count] = Source{};
  }
  template <class Save> bool unsubscribe(unsigned i, Save save) {
    if (i >= count)
      return false;
    auto removed = sources[i];
    remove(i);
    if (save())
      return true;
    if (i != count)
      sources[count] = sources[i];
    sources[i] = removed;
    ++count;
    return false;
  }
  template <class Verify>
  bool accept(const uint8_t *data, size_t size, uint32_t now, Verify verify) {
    if (size < 94 || size > 165 || memcmp(data, "IH\1\3", 4) || !data[28] ||
        size != 93u + data[28] || memchr(data + 29, 0, data[28]))
      return false;
    uint32_t issued, sequence;
    memcpy(&issued, data + 20, 4);
    memcpy(&sequence, data + 24, 4);
    if (uint64_t(issued) > uint64_t(now) + 300)
      return false;
    constexpr char domain[] = "MioHere.announcement.v1";
    uint8_t signedBytes[sizeof(domain) + 101];
    memcpy(signedBytes, domain, sizeof(domain));
    memcpy(signedBytes + sizeof(domain), data, size - 64);
    for (unsigned i = 0; i < count; ++i) {
      auto &src = sources[i];
      if (!src.grant.permits(now, issued) || !src.news.newer(sequence))
        continue;
      if (!verify(src.key, data + 4, signedBytes, sizeof(domain) + size - 64,
                  data + size - 64))
        continue;
      return src.news.append(sequence, now, data + 29, data[28]);
    }
    return false;
  }
};
} // namespace handheld
