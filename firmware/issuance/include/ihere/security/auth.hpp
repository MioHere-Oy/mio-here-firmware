#pragma once
#include <cstddef>
#include <cstdint>
#include "ihere/core/types.hpp"

namespace ihere::security {
enum class ManifestRejectReason : std::uint8_t {
  None, Malformed, UnknownIssuer, WrongScope, Expired, Rollback, BadSignature
};
class ManifestVerifier {
 public:
  virtual ~ManifestVerifier() = default;
  virtual ManifestRejectReason verify(const std::uint8_t* data, std::size_t size) = 0;
  // The verifier is reused for multiple maintenance frames. The composition
  // root supplies the current trusted protocol epoch immediately before an
  // install so validity windows are evaluated at runtime rather than against
  // a boot-time constant.
  virtual void set_trusted_epoch(std::uint32_t trusted_epoch) {
    (void)trusted_epoch;
  }
};
class RuntimeAuth {
 public:
  virtual ~RuntimeAuth() = default;
  virtual RuntimeAuthState evaluate(std::uint32_t trusted_epoch) = 0;
};
}  // namespace ihere::security
