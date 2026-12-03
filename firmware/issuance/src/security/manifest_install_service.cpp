#include "ihere/security/manifest_install_service.hpp"
#include <array>
#include <cstring>
#include "ihere/security/compact_manifest_verifier.hpp"
#include "ihere/security/ed25519_manifest_verifier.hpp"
#include "ihere/security/provisioning_payload.hpp"

namespace ihere::security {
namespace {
std::uint32_t get_u32(const std::uint8_t* in) {
  return static_cast<std::uint32_t>(in[0]) |
         (static_cast<std::uint32_t>(in[1]) << 8) |
         (static_cast<std::uint32_t>(in[2]) << 16) |
         (static_cast<std::uint32_t>(in[3]) << 24);
}

std::uint16_t get_u16(const std::uint8_t* in) {
  return static_cast<std::uint16_t>(in[0] | (in[1] << 8));
}

std::uint8_t expected_scope(storage::RecordType type) {
  switch (type) {
    case storage::RecordType::DeviceMaterial:
      return 0x01;
    case storage::RecordType::KeySchedule:
      return 0x02;
    case storage::RecordType::Authorization:
      return 0x04;
    case storage::RecordType::ProductSettings:
      return 0x08;
  }
  return 0;
}

}  // namespace

bool ManifestInstallService::read_compact_manifest_metadata(const std::uint8_t* manifest,
                                                            std::size_t size,
                                                            std::uint8_t& scope,
                                                            std::uint32_t& version,
                                                            const std::uint8_t*& payload,
                                                            std::size_t& payload_size) {
  scope = 0;
  version = 0;
  payload = nullptr;
  payload_size = 0;
  constexpr std::size_t kHeaderSize = 20;
  constexpr std::size_t kPayloadHashSize = 32;
  constexpr std::size_t kPayloadLenSize = 2;
  constexpr std::size_t kPayloadLenOffset = kHeaderSize + kPayloadHashSize;
  constexpr std::size_t kPayloadOffset = kPayloadLenOffset + kPayloadLenSize;
  if (manifest == nullptr ||
      size < kPayloadOffset + Ed25519ManifestVerifier::kSignatureSize) {
    return false;
  }
  const auto magic = get_u32(manifest + 0);
  const auto manifest_format = manifest[4];
  if (magic != CompactManifestVerifier::kMagic ||
      manifest_format != CompactManifestVerifier::kVersion) {
    return false;
  }
  scope = manifest[5];
  version = get_u32(manifest + 8);
  payload_size = get_u16(manifest + kPayloadLenOffset);
  if (payload_size > size - kPayloadOffset - Ed25519ManifestVerifier::kSignatureSize) {
    return false;
  }
  if (kPayloadOffset + payload_size + Ed25519ManifestVerifier::kSignatureSize != size) {
    return false;
  }
  payload = manifest + kPayloadOffset;
  return true;
}

ManifestInstallResult ManifestInstallService::install(storage::RecordType type,
                                                      std::uint32_t version,
                                                      const std::uint8_t* manifest,
                                                      std::size_t size,
                                                      const char* expected_hardware_uid) {
  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                   "manifest.install.start");
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "record_type", static_cast<std::uint8_t>(type));
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "manifest_version", version);
    logger_->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Signature,
                       "manifest_size", static_cast<std::uint32_t>(size));
    logger_->hex(diagnostics::LogLevel::Trace, diagnostics::LogCategory::Signature,
                 "manifest_bytes", manifest, size);
  }

  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                   "manifest.verify.call");
  }
  const auto reject = verifier_.verify(manifest, size);
  if (logger_ != nullptr) {
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "verify_result", static_cast<std::uint8_t>(reject));
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                   "manifest.verify.return");
  }
  if (reject != ManifestRejectReason::None) return ManifestInstallResult::VerifyRejected;

  std::uint8_t scope = 0;
  std::uint32_t manifest_version = 0;
  const std::uint8_t* payload = nullptr;
  std::size_t payload_size = 0;
  if (!read_compact_manifest_metadata(manifest, size, scope, manifest_version,
                                      payload, payload_size) ||
      (scope & expected_scope(type)) != expected_scope(type)) {
    return ManifestInstallResult::VerifyRejected;
  }
  if (expected_hardware_uid != nullptr) {
    const ProvisioningPayloadView view(payload, payload_size);
    if (!view.matches_record_type(type) ||
        !view.targets_hardware(expected_hardware_uid)) {
      if (logger_ != nullptr) {
        logger_->event(diagnostics::LogLevel::Error,
                       diagnostics::LogCategory::Signature,
                       !view.matches_record_type(type)
                           ? "manifest.payload_record_type_mismatch"
                           : "manifest.target_hardware_uid_mismatch");
      }
      return ManifestInstallResult::VerifyRejected;
    }
  }
  version = manifest_version;

  // The A/B storage adapter deliberately accepts any numeric version so it
  // can remain a generic persistence primitive. Manifest rollback and
  // same-version substitution belong at this authenticated boundary.
  const auto current = storage_.status(type);
  if (current.valid && manifest_version < current.version) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Signature,
                     "manifest.rollback_rejected_by_storage_version");
      logger_->field_u32(diagnostics::LogLevel::Error,
                         diagnostics::LogCategory::Signature,
                         "stored_record_version", current.version);
    }
    return ManifestInstallResult::VerifyRejected;
  }
  if (current.valid && manifest_version == current.version) {
    std::array<std::uint8_t, 256> existing{};
    std::size_t existing_size = 0;
    if (!storage_.read(type, existing.data(), existing.size(), existing_size) ||
        existing_size != payload_size ||
        std::memcmp(existing.data(), payload, payload_size) != 0) {
      if (logger_ != nullptr) {
        logger_->event(diagnostics::LogLevel::Error,
                       diagnostics::LogCategory::Signature,
                       "manifest.same_version_payload_conflict");
      }
      return ManifestInstallResult::VerifyRejected;
    }
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Info,
                     diagnostics::LogCategory::Storage,
                     "manifest.install.idempotent_existing_record");
    }
    return ManifestInstallResult::Installed;
  }
  if (logger_ != nullptr) {
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "manifest_payload_size", static_cast<std::uint32_t>(payload_size));
    logger_->hex(diagnostics::LogLevel::Trace, diagnostics::LogCategory::Signature,
                 "manifest_payload", payload, payload_size);
  }

  if (!storage_.stage(type, version, payload, payload_size)) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "manifest.stage_failed");
    }
    return ManifestInstallResult::StageFailed;
  }
  if (!storage_.commit(type)) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "manifest.commit_failed");
    }
    return ManifestInstallResult::CommitFailed;
  }
  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                   "manifest.install.ok");
  }
  return ManifestInstallResult::Installed;
}
}  // namespace ihere::security
