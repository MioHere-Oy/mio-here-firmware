#pragma once

#include <cstddef>
#include <cstdint>

#include "ihere/storage/key_storage.hpp"

namespace ihere::security {

enum class ProvisioningPayloadKind : std::uint8_t {
  DeviceMaterial = 0,
  KeySchedule = 1,
  Authorization = 2,
  ProductSettings = 3
};

// Typed, signed IHMF payload envelope shared by provisioning, maintenance,
// storage loading and diagnostics. Keeping all offsets here prevents the
// firmware and factory tool from silently developing different binary layouts.
class ProvisioningPayloadView {
 public:
  static constexpr std::uint32_t kMagic = 0x56504849;  // IHPV little endian
  static constexpr std::uint8_t kVersion = 1;
  static constexpr std::size_t kTargetHardwareUidOffset = 8;
  static constexpr std::size_t kTargetHardwareUidSize = 16;
  static constexpr std::size_t kDeviceMaterialSize = 128;
  static constexpr std::size_t kKeyScheduleSize = 72;

  ProvisioningPayloadView(const std::uint8_t* data, std::size_t size)
      : data_(data), size_(size) {}

  bool valid() const;
  ProvisioningPayloadKind kind() const;
  bool matches_record_type(storage::RecordType type) const;
  bool targets_hardware(const char* hardware_uid) const;

  std::uint8_t region_profile() const;
  std::uint8_t radio_profile() const;
  std::uint32_t key_schedule_id() const;
  const std::uint8_t* device_seed() const;
  const std::uint8_t* schedule_seed() const;
  std::uint32_t schedule_valid_from() const;
 std::uint32_t schedule_valid_until() const;

 private:
  static std::uint16_t read_u16(const std::uint8_t* data);
  static std::uint32_t read_u32(const std::uint8_t* data);
  bool has_valid_target_hardware_uid() const;

  const std::uint8_t* data_{nullptr};
  std::size_t size_{0};
};

}  // namespace ihere::security
