#include "ihere/security/issuance_state.hpp"
#include "ihere/security/provisioning_payload.hpp"
#include "ihere/security/runtime_auth_store.hpp"

namespace ihere::security {
IssuanceState evaluate_issuance(const VerifiedIssuanceStorage& store,
                              bool phone_time_known, std::uint32_t now,
                              std::uint8_t expected_region,
                              std::uint8_t expected_radio_profile) {
  using storage::RecordType;
  std::uint8_t device_bytes[128]{}, schedule_bytes[72]{};
  std::size_t size=0;
  if (!store.read(RecordType::DeviceMaterial,device_bytes,sizeof(device_bytes),size) || size!=128 ||
      !store.read(RecordType::KeySchedule,schedule_bytes,sizeof(schedule_bytes),size) || size!=72)
    return IssuanceState::RecoveryRequired;
  const ProvisioningPayloadView device(device_bytes,sizeof(device_bytes)),
                                schedule(schedule_bytes,sizeof(schedule_bytes));
  RuntimeAuthRecord auth{};
  if (!store.read(RecordType::Authorization,reinterpret_cast<std::uint8_t*>(&auth),sizeof(auth),size) ||
      size!=sizeof(auth) || auth.magic!=RuntimeAuthRecord::kMagic ||
      auth.state!=static_cast<std::uint8_t>(RuntimeAuthState::AuthOk) ||
      device.region_profile()!=expected_region || device.radio_profile()!=expected_radio_profile ||
      device.region_profile()!=schedule.region_profile() ||
      device.radio_profile()!=schedule.radio_profile() ||
      auth.region_profile!=device.region_profile() ||
      auth.key_schedule_version!=schedule.key_schedule_id() ||
      auth.valid_from_epoch!=store.valid_from(RecordType::DeviceMaterial) ||
      auth.valid_until_epoch!=store.valid_until(RecordType::DeviceMaterial))
    return IssuanceState::RecoveryRequired;
  if (!phone_time_known) return IssuanceState::PhoneTimeRequired;
  if (now<auth.valid_from_epoch || now>auth.valid_until_epoch ||
      now<store.valid_from(RecordType::KeySchedule) || now>store.valid_until(RecordType::KeySchedule) ||
      now<schedule.schedule_valid_from() || now>schedule.schedule_valid_until())
    return IssuanceState::Expired;
  return IssuanceState::Ready;
}
}
