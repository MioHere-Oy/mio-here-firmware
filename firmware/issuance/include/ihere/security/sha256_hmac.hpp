#pragma once
#include <cstddef>
#include <cstdint>

namespace ihere::security {
class Sha256 {
 public:
  static constexpr std::size_t kBlockSize = 64;
  static constexpr std::size_t kDigestSize = 32;

  Sha256();
  void update(const std::uint8_t* data, std::size_t size);
  void final(std::uint8_t out[kDigestSize]);
  static void digest(const std::uint8_t* data, std::size_t size,
                     std::uint8_t out[kDigestSize]);

 private:
  void transform(const std::uint8_t block[kBlockSize]);

  std::uint32_t state_[8]{};
  std::uint8_t buffer_[kBlockSize]{};
  std::uint64_t bit_count_{0};
  std::size_t buffer_size_{0};
};

class HmacSha256 {
 public:
  static void compute(const std::uint8_t* key, std::size_t key_size,
                      const std::uint8_t* data, std::size_t data_size,
                      std::uint8_t out[Sha256::kDigestSize]);
};

class HkdfSha256 {
 public:
  static void extract(const std::uint8_t* salt, std::size_t salt_size,
                      const std::uint8_t* ikm, std::size_t ikm_size,
                      std::uint8_t prk[Sha256::kDigestSize]);
  static bool expand(const std::uint8_t prk[Sha256::kDigestSize],
                     const std::uint8_t* info, std::size_t info_size,
                     std::uint8_t* out, std::size_t out_size);
  static bool derive(const std::uint8_t* salt, std::size_t salt_size,
                     const std::uint8_t* ikm, std::size_t ikm_size,
                     const std::uint8_t* info, std::size_t info_size,
                     std::uint8_t* out, std::size_t out_size);
};
}  // namespace ihere::security
