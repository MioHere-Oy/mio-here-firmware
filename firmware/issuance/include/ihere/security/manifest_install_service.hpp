#pragma once
#include <cstddef>
#include <cstdint>
#include "ihere/diagnostics/logger.hpp"
#include "ihere/security/auth.hpp"
#include "ihere/storage/key_storage.hpp"

namespace ihere::security {
enum class ManifestInstallResult : std::uint8_t {
  Installed,
  VerifyRejected,
  StageFailed,
  CommitFailed
};

class ManifestInstallService {
 public:
  ManifestInstallService(ManifestVerifier& verifier,
                         storage::KeyStorage& storage,
                         diagnostics::Logger* logger = nullptr)
      : verifier_(verifier), storage_(storage), logger_(logger) {}

  ManifestInstallResult install(storage::RecordType type,
                                std::uint32_t version,
                                const std::uint8_t* manifest,
                                std::size_t size,
                                const char* expected_hardware_uid = nullptr);

  void set_trusted_epoch(std::uint32_t trusted_epoch) {
    verifier_.set_trusted_epoch(trusted_epoch);
  }

  static bool read_compact_manifest_metadata(const std::uint8_t* manifest,
                                             std::size_t size,
                                             std::uint8_t& scope,
                                             std::uint32_t& version,
                                             const std::uint8_t*& payload,
                                             std::size_t& payload_size);

 private:
  ManifestVerifier& verifier_;
  storage::KeyStorage& storage_;
  diagnostics::Logger* logger_{nullptr};
};
}  // namespace ihere::security
