#include "ihere/security/provisioning_payload.hpp"
#include "ihere/security/device_identity.hpp"

#include <cstring>

namespace ihere::security {

std::uint16_t ProvisioningPayloadView::read_u16(const std::uint8_t* data) {
  return static_cast<std::uint16_t>(data[0]) |
         (static_cast<std::uint16_t>(data[1]) << 8);
}

std::uint32_t ProvisioningPayloadView::read_u32(const std::uint8_t* data) {
  return static_cast<std::uint32_t>(data[0]) |
         (static_cast<std::uint32_t>(data[1]) << 8) |
         (static_cast<std::uint32_t>(data[2]) << 16) |
         (static_cast<std::uint32_t>(data[3]) << 24);
}

bool ProvisioningPayloadView::has_valid_target_hardware_uid() const {
  if (data_ == nullptr ||
      size_ < kTargetHardwareUidOffset + kTargetHardwareUidSize) {
    return false;
  }
  for (std::size_t i = 0; i < kTargetHardwareUidSize; ++i) {
    const auto value = data_[kTargetHardwareUidOffset + i];
    if (!((value >= '0' && value <= '9') ||
          (value >= 'A' && value <= 'F'))) {
      return false;
    }
  }
  return true;
}

bool ProvisioningPayloadView::valid() const {
  if (data_ == nullptr || size_ < kTargetHardwareUidOffset + kTargetHardwareUidSize ||
      read_u32(data_) != kMagic || data_[4] != kVersion ||
      !has_valid_target_hardware_uid()) {
    return false;
  }
  switch (kind()) {
    case ProvisioningPayloadKind::DeviceMaterial: {
      if (size_ != kDeviceMaterialSize || key_schedule_id() == 0) {
        return false;
      }
      std::uint8_t nonzero=0;
      for(std::size_t i=32;i<64;i++)nonzero|=data_[i];
      if(!nonzero)return false;
      const auto device_id_size = read_u16(data_ + 26);
      return std::size_t{64} + device_id_size <= size_&&valid_miohere_device_id(data_+64,device_id_size);
    }
    case ProvisioningPayloadKind::KeySchedule: {
      if(size_!=kKeyScheduleSize)return false;
      std::uint8_t nonzero=0;
      for(std::size_t i=40;i<72;i++)nonzero|=data_[i];
      return nonzero && data_[6] == 0x07 &&
             key_schedule_id() != 0 &&
             schedule_valid_from() <= schedule_valid_until();
    }
    case ProvisioningPayloadKind::Authorization:
    case ProvisioningPayloadKind::ProductSettings:
      return false;  // Reserved until their independently signed V1 layouts land.
  }
  return false;
}

ProvisioningPayloadKind ProvisioningPayloadView::kind() const {
  return data_ == nullptr || size_ < 6
             ? ProvisioningPayloadKind::ProductSettings
             : static_cast<ProvisioningPayloadKind>(data_[5]);
}

bool ProvisioningPayloadView::matches_record_type(storage::RecordType type) const {
  if (!valid()) return false;
  return static_cast<std::uint8_t>(kind()) == static_cast<std::uint8_t>(type);
}

bool ProvisioningPayloadView::targets_hardware(const char* hardware_uid) const {
  if (!valid() || hardware_uid == nullptr) return false;
  return std::memcmp(data_ + kTargetHardwareUidOffset, hardware_uid,
                     kTargetHardwareUidSize) == 0 &&
         hardware_uid[kTargetHardwareUidSize] == '\0';
}

std::uint8_t ProvisioningPayloadView::region_profile() const {
  return valid() ? data_[24] : 0;
}

std::uint8_t ProvisioningPayloadView::radio_profile() const {
  return valid() ? data_[25] : 0;
}

std::uint32_t ProvisioningPayloadView::key_schedule_id() const {
  return data_ != nullptr && size_ >= 32 ? read_u32(data_ + 28) : 0;
}

const std::uint8_t* ProvisioningPayloadView::device_seed() const {
  return valid() && kind() == ProvisioningPayloadKind::DeviceMaterial
             ? data_ + 32
             : nullptr;
}

const std::uint8_t* ProvisioningPayloadView::schedule_seed() const {
  return valid() && kind() == ProvisioningPayloadKind::KeySchedule
             ? data_ + 40
             : nullptr;
}

std::uint32_t ProvisioningPayloadView::schedule_valid_from() const {
  return data_ != nullptr && size_ >= 40 ? read_u32(data_ + 32) : 0;
}

std::uint32_t ProvisioningPayloadView::schedule_valid_until() const {
  return data_ != nullptr && size_ >= 40 ? read_u32(data_ + 36) : 0;
}

}  // namespace ihere::security
