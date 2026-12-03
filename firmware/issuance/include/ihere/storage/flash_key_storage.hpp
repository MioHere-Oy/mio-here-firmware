#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include "ihere/diagnostics/logger.hpp"
#include "ihere/storage/key_record_codec.hpp"
#include "ihere/storage/key_storage.hpp"

namespace ihere::storage {
class FlashBlockDevice {
 public:
  virtual ~FlashBlockDevice() = default;
  virtual std::size_t size() const = 0;
  virtual std::size_t erase_block_size() const = 0;
  virtual bool read(std::size_t offset, std::uint8_t* out, std::size_t size) const = 0;
  virtual bool erase(std::size_t offset, std::size_t size) = 0;
  virtual bool program(std::size_t offset, const std::uint8_t* data, std::size_t size) = 0;
};

class FlashKeyStorage final : public KeyStorage {
 public:
  FlashKeyStorage(FlashBlockDevice& flash, diagnostics::Logger* logger = nullptr);

  RecordStatus status(RecordType type) const override;
  bool read(RecordType type, std::uint8_t* out, std::size_t capacity,
            std::size_t& written) const override;
  bool stage(RecordType type, std::uint32_t version,
             const std::uint8_t* data, std::size_t size) override;
  bool commit(RecordType type) override;
  void recover() override;
  bool reset_derived_authorization() override;
  bool discard_unverified_material(RecordType type) override;
  bool read_previous_schedule(std::uint8_t* out,std::size_t capacity,std::size_t& written,std::uint32_t& version) const override;

 private:
  static constexpr std::size_t kRecordTypes = 4;
  static constexpr std::size_t kSlotsPerRecord = 2;
  static constexpr std::size_t kSlotSize = 4096;
  static constexpr std::size_t kMarkerSize = 4;
  static constexpr std::size_t kSlotDataSize = kSlotSize - kMarkerSize;
  static constexpr std::uint32_t kActiveMarker = 0xAC71AC71;
  static constexpr std::uint32_t kEmptyMarker = 0xFFFFFFFF;

  std::size_t slot_offset(RecordType type, std::uint8_t slot) const;
  bool decode_slot(RecordType type, std::uint8_t slot,
                   std::uint8_t* buffer, std::size_t buffer_size,
                   KeyRecordView& view) const;
  std::uint8_t select_active_slot(RecordType type, KeyRecordView* view = nullptr) const;
  bool write_marker(std::size_t offset, std::uint32_t value);
  bool read_marker(std::size_t offset, std::uint32_t& value) const;

  FlashBlockDevice& flash_;
  diagnostics::Logger* logger_{nullptr};
  // Storage operations are serialized by the maintenance loop. Reusing this
  // workspace keeps the 4 KiB slot buffer out of the loop task call stack.
  mutable std::array<std::uint8_t, kSlotDataSize> scratch_{};
};
}  // namespace ihere::storage
