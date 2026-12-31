#pragma once
#include "ihere/security/sha256_hmac.hpp"
#include "ihere/storage/key_storage.hpp"
#include <cstring>

// Only report an activated, signed V1 record read back from local storage.
struct InstallDigest {
  uint8_t manifest[32]{}, payload[32]{};
  bool verify(const ihere::storage::KeyStorage& backing, ihere::storage::RecordType type,
              const uint8_t* expected, size_t n) {
    using ihere::storage::RecordType;
    *this = {};
    uint8_t stored[246]{};
    size_t size = 0;
    const bool match = expected &&
        ((type == RecordType::DeviceMaterial && n == 246) ||
         (type == RecordType::KeySchedule && n == 190)) &&
        backing.read(type, stored, sizeof(stored), size) && size == n &&
        std::memcmp(stored, expected, size) == 0;
    if (match) {
      ihere::security::Sha256::digest(stored, size, manifest);
      ihere::security::Sha256::digest(stored + 54, size - 118, payload);
    }
    for (volatile auto& byte : stored) byte = 0;
    return match;
  }
};
