#include "ihere/security/ed25519_manifest_verifier.hpp"
#include <cstring>
#include "ihere/security/sha256_hmac.hpp"
extern "C" {
#include "ihere/security/tweetnacl/tweetnacl.h"
}

namespace ihere::security {
namespace {
std::uint32_t get_u32(const std::uint8_t* in) {
  return static_cast<std::uint32_t>(in[0]) |
         (static_cast<std::uint32_t>(in[1]) << 8) |
         (static_cast<std::uint32_t>(in[2]) << 16) |
         (static_cast<std::uint32_t>(in[3]) << 24);
}

bool ed25519_verify_detached(Ed25519VerificationWorkspace& workspace,
                             const std::uint8_t* sig, const std::uint8_t* msg,
                             std::size_t msg_size, const std::uint8_t* pk) {
  if (msg_size + Ed25519ManifestVerifier::kSignatureSize >
      Ed25519VerificationWorkspace::kCapacity) {
    return false;
  }
  std::memcpy(workspace.signed_message.data(), sig, Ed25519ManifestVerifier::kSignatureSize);
  std::memcpy(workspace.signed_message.data() + Ed25519ManifestVerifier::kSignatureSize,
              msg, msg_size);
  unsigned long long opened_len = 0;
  return crypto_sign_open(workspace.opened_message.data(), &opened_len,
                          workspace.signed_message.data(),
                          static_cast<unsigned long long>(msg_size + Ed25519ManifestVerifier::kSignatureSize),
                          pk) == 0 &&
         opened_len == msg_size &&
         std::memcmp(workspace.opened_message.data(), msg, msg_size) == 0;
}
}  // namespace

Ed25519ManifestVerifier::Ed25519ManifestVerifier(const std::uint8_t public_key[kPublicKeySize],
                                                 std::uint32_t minimum_version,
                                                 std::uint32_t trusted_epoch,
                                                 std::uint8_t required_scope,
                                                 Ed25519VerificationWorkspace& workspace,
                                                 diagnostics::Logger* logger)
    : minimum_version_(minimum_version),
      trusted_epoch_(trusted_epoch),
      required_scope_(required_scope),
      workspace_(workspace),
      logger_(logger) {
  if (public_key != nullptr) std::memcpy(public_key_.data(), public_key, public_key_.size());
}

ManifestRejectReason Ed25519ManifestVerifier::verify(const std::uint8_t* data,
                                                     std::size_t size) {
  if (data == nullptr || size < 54 + kSignatureSize ||
      size > Ed25519VerificationWorkspace::kCapacity) {
    return ManifestRejectReason::Malformed;
  }
  const auto signed_size = size - kSignatureSize;
  const auto magic = get_u32(data);
  const auto version = data[4];
  const auto scope = data[5];
  const auto manifest_version = get_u32(data + 8);
  const auto valid_from = get_u32(data + 12);
  const auto valid_until = get_u32(data + 16);
  const auto* sig = data + signed_size;
  const std::size_t payload_size = static_cast<std::size_t>(data[52]) |
                                  (static_cast<std::size_t>(data[53]) << 8);
  if (data[6] != 0 || data[7] != 0 || payload_size != signed_size - 54) {
    return ManifestRejectReason::Malformed;
  }
  std::uint8_t payload_hash[Sha256::kDigestSize]{};
  Sha256::digest(data + 54, payload_size, payload_hash);
  std::uint8_t difference = 0;
  for (std::size_t i = 0; i < sizeof(payload_hash); ++i) difference |= payload_hash[i] ^ data[20+i];
  if (difference != 0) return ManifestRejectReason::Malformed;
  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                   "ed25519_manifest.verify.start");
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "manifest_magic", magic);
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "manifest_version", manifest_version);
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "manifest_scope", scope);
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "manifest_valid_from", valid_from);
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                       "manifest_valid_until", valid_until);
    logger_->hex(diagnostics::LogLevel::Trace, diagnostics::LogCategory::Signature,
                 "manifest_verify_input", data, signed_size);
    logger_->hex(diagnostics::LogLevel::Trace, diagnostics::LogCategory::Signature,
                 "manifest_signature", sig, kSignatureSize);
    logger_->hex(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Signature,
                 "manifest_signer_public_key", public_key_.data(), public_key_.size());
  }
  if (magic != kMagic || version != kVersion) return ManifestRejectReason::Malformed;
  if ((scope & required_scope_) != required_scope_) return ManifestRejectReason::WrongScope;
  if (manifest_version < minimum_version_) return ManifestRejectReason::Rollback;
  if (trusted_epoch_ < valid_from || trusted_epoch_ > valid_until)
    return ManifestRejectReason::Expired;
  const bool ok = ed25519_verify_detached(workspace_, sig, data, signed_size, public_key_.data());
  if (logger_ != nullptr) {
    logger_->field_bool(diagnostics::LogLevel::Info, diagnostics::LogCategory::Signature,
                        "manifest_verify_ok", ok);
  }
  return ok ? ManifestRejectReason::None : ManifestRejectReason::BadSignature;
}
}  // namespace ihere::security
