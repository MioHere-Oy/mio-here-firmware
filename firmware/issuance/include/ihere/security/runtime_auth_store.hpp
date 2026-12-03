#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include "ihere/diagnostics/logger.hpp"
#include "ihere/security/auth.hpp"
#include "ihere/storage/key_storage.hpp"

namespace ihere::security {
struct RuntimeAuthRecord {
  static constexpr std::uint32_t kMagic = 0x49484155;  // IHAU
  std::uint32_t magic{kMagic};
  std::uint8_t state{static_cast<std::uint8_t>(RuntimeAuthState::Unprovisioned)};
  std::uint8_t region_profile{0};
  std::uint16_t flags{0};
  std::uint32_t valid_from_epoch{0};
  std::uint32_t valid_until_epoch{0};
  std::uint32_t key_schedule_version{0};
};

class StoredRuntimeAuth final : public RuntimeAuth {
 public:
  StoredRuntimeAuth(storage::KeyStorage& storage, diagnostics::Logger* logger = nullptr)
      : storage_(storage), logger_(logger) {}
  RuntimeAuthState evaluate(std::uint32_t trusted_epoch) override;

 private:
  storage::KeyStorage& storage_;
  diagnostics::Logger* logger_{nullptr};
};

class KeyMaterialLoader final {
 public:
  static constexpr std::size_t kMaxMaterialSize = 256;
  explicit KeyMaterialLoader(storage::KeyStorage& storage,
                             diagnostics::Logger* logger = nullptr)
      : storage_(storage), logger_(logger) {}

  bool load(storage::RecordType type, std::uint8_t* out, std::size_t capacity,
            std::size_t& written, std::uint32_t& version) const;

 private:
  storage::KeyStorage& storage_;
  diagnostics::Logger* logger_{nullptr};
};
}  // namespace ihere::security
