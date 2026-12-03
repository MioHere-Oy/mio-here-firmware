#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include "ihere/diagnostics/logger.hpp"
#include "ihere/security/auth.hpp"
#include "ihere/security/sha256_hmac.hpp"

namespace ihere::security {
class CompactManifestVerifier final : public ManifestVerifier {
 public:
  static constexpr std::uint32_t kMagic = 0x49484D46;  // IHMF
  static constexpr std::uint8_t kVersion = 1;
  static constexpr std::size_t kKeySize = Sha256::kDigestSize;
  static constexpr std::size_t kSignatureSize = Sha256::kDigestSize;

  CompactManifestVerifier(const std::uint8_t root_key[kKeySize],
                          std::uint32_t minimum_version,
                          std::uint32_t trusted_epoch,
                          std::uint8_t required_scope,
                          diagnostics::Logger* logger = nullptr);

  ManifestRejectReason verify(const std::uint8_t* data, std::size_t size) override;
  void set_trusted_epoch(std::uint32_t trusted_epoch) override {
    trusted_epoch_ = trusted_epoch;
  }

 private:
  std::array<std::uint8_t, kKeySize> root_key_{};
  std::uint32_t minimum_version_{0};
  std::uint32_t trusted_epoch_{0};
  std::uint8_t required_scope_{0};
  diagnostics::Logger* logger_{nullptr};
};
}  // namespace ihere::security
