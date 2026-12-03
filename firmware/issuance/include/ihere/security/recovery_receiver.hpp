#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace ihere::security {
// Device-only ephemeral key. Callers supply hardware CSPRNG bytes; no fallback.
// Decryption authorizes no flash writes: every inner manifest must still pass
// the existing issuer-signature, UID, scope and rollback checks.
class RecoveryReceiver {
 public:
  static constexpr std::size_t kRequestSize=69;
  static constexpr std::size_t kMaximumBundle=1024;
  static constexpr std::uint32_t kLifetimeMs=120000;
  ~RecoveryReceiver(){clear();}
  RecoveryReceiver()=default;
  RecoveryReceiver(const RecoveryReceiver&)=delete;
  RecoveryReceiver& operator=(const RecoveryReceiver&)=delete;
  bool begin(const char* uid,const std::uint8_t entropy[48],std::uint32_t now,
             std::uint8_t request[kRequestSize]);
  bool open(const std::uint8_t* sealed,std::size_t size,std::uint32_t now,
            std::uint8_t* plain,std::size_t capacity,std::size_t& written);
  void clear();
 private:
  std::array<std::uint8_t,32> secret_{};
  std::array<std::uint8_t,kRequestSize> request_{};
  std::uint32_t started_{0};
  bool active_{false};
};
}
