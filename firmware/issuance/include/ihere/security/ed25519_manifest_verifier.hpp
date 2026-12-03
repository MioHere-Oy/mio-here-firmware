#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include "ihere/diagnostics/logger.hpp"
#include "ihere/security/auth.hpp"

namespace ihere::security {
struct Ed25519VerificationWorkspace {
  static constexpr std::size_t kCapacity = 4096;
  std::array<std::uint8_t, kCapacity> signed_message{};
  std::array<std::uint8_t, kCapacity> opened_message{};
};

class Ed25519ManifestVerifier final : public ManifestVerifier {
 public:
  static constexpr std::uint32_t kMagic = 0x49484D46;  // IHMF
  static constexpr std::uint8_t kVersion = 1;
  static constexpr std::size_t kPublicKeySize = 32;
  static constexpr std::size_t kSignatureSize = 64;

  Ed25519ManifestVerifier(const std::uint8_t public_key[kPublicKeySize],
                          std::uint32_t minimum_version,
                          std::uint32_t trusted_epoch,
                          std::uint8_t required_scope,
                          Ed25519VerificationWorkspace& workspace,
                          diagnostics::Logger* logger = nullptr);

  ManifestRejectReason verify(const std::uint8_t* data, std::size_t size) override;
  void set_trusted_epoch(std::uint32_t trusted_epoch) override {
    trusted_epoch_ = trusted_epoch;
  }

 private:
  std::array<std::uint8_t, kPublicKeySize> public_key_{};
  std::uint32_t minimum_version_{0};
  std::uint32_t trusted_epoch_{0};
  std::uint8_t required_scope_{0};
  Ed25519VerificationWorkspace& workspace_;
  diagnostics::Logger* logger_{nullptr};
};
}  // namespace ihere::security
