#pragma once
#include <cstddef>
#include <cstdint>
namespace ihere::security {
class RecoveryCredentialProof {
 public:
  static constexpr std::size_t kMaximumSize=169;
  static bool create(const std::uint8_t device_seed[32],const char* hardware_uid,
                     const char* device_id,std::uint32_t device_version,
                     const std::uint8_t recovery_public_key[32],
                     const std::uint8_t credential_id[16],
                     std::uint8_t* out,std::size_t capacity,std::size_t& written);
  static bool verify(const std::uint8_t device_seed[32],const char* hardware_uid,
                     const std::uint8_t* proof,std::size_t size);
};
}
