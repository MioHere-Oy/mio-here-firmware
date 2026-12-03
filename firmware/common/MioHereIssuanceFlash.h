#pragma once
#include <stdint.h>
#include <stddef.h>
#include "ihere/storage/flash_key_storage.hpp"

// Below MeshCore's existing D4000..F3FFF application/bond filesystems.
// Linker, image packaging and App recovery validation must share this limit.
class MioHereIssuanceFlash final : public ihere::storage::FlashBlockDevice {
 public:
  static constexpr uint32_t kStart = 0xCC000;
  static constexpr uint32_t kSize = 0x8000;
  static constexpr uint32_t kPageSize = 0x1000;
  std::size_t size() const override { return kSize; }
  std::size_t erase_block_size() const override { return kPageSize; }
  bool read(std::size_t offset, uint8_t* out, std::size_t count) const override;
  bool erase(std::size_t offset, std::size_t count) override;
  bool program(std::size_t offset, const uint8_t* data, std::size_t count) override;
 private:
  static bool range(std::size_t offset, std::size_t count) {
    return offset <= kSize && count <= kSize-offset;
  }
};
