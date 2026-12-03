#include "ihere/security/provisioning_activation_service.hpp"

#include "ihere/security/runtime_auth_store.hpp"

namespace ihere::security {
namespace {

constexpr const char* result_text(ProvisioningActivationResult result) {
  switch (result) {
    case ProvisioningActivationResult::Activated:
      return "activated";
    case ProvisioningActivationResult::AlreadyCurrent:
      return "already_current";
    case ProvisioningActivationResult::StagedOnly:
      return "staged_only";
    case ProvisioningActivationResult::Malformed:
      return "malformed";
    case ProvisioningActivationResult::MissingKeySchedule:
      return "missing_key_schedule";
    case ProvisioningActivationResult::KeyScheduleMismatch:
      return "key_schedule_mismatch";
    case ProvisioningActivationResult::RegionMismatch:
      return "region_mismatch";
    case ProvisioningActivationResult::StorageFailure:
      return "storage_failure";
  }
  return "unknown";
}

}  // namespace

bool ProvisioningActivationService::read_payload(
    storage::RecordType type, std::uint8_t* out, std::size_t capacity,
    std::size_t& written) const {
  written = 0;
  const auto status = storage_.status(type);
  return status.valid && storage_.read(type, out, capacity, written);
}

bool ProvisioningActivationService::read_authorization(
    RuntimeAuthRecord& record, std::uint32_t& record_version) const {
  record = {};
  record_version = 0;
  std::size_t written = 0;
  const auto status = storage_.status(storage::RecordType::Authorization);
  if (!status.valid ||
      !storage_.read(storage::RecordType::Authorization,
                     reinterpret_cast<std::uint8_t*>(&record), sizeof(record),
                     written) ||
      written != sizeof(record) || record.magic != RuntimeAuthRecord::kMagic) {
    return false;
  }
  record_version = status.version;
  return true;
}

void ProvisioningActivationService::log_result(
    const char* operation, ProvisioningActivationResult result) const {
  if (logger_ == nullptr) return;
  logger_->event(succeeded(result) ? diagnostics::LogLevel::Info
                                   : diagnostics::LogLevel::Error,
                 diagnostics::LogCategory::Auth, operation);
  logger_->field(succeeded(result) ? diagnostics::LogLevel::Info
                                   : diagnostics::LogLevel::Error,
                 diagnostics::LogCategory::Auth,
                 "provisioning_activation_result", result_text(result));
}

ProvisioningActivationResult
ProvisioningActivationService::activate_device_material(
    const ProvisioningPayloadView& device, std::uint32_t record_version,
    std::uint32_t valid_from_epoch, std::uint32_t valid_until_epoch) {
  if (!device.valid() ||
      device.kind() != ProvisioningPayloadKind::DeviceMaterial ||
      valid_from_epoch > valid_until_epoch) {
    log_result("provisioning_activation.device_material",
               ProvisioningActivationResult::Malformed);
    return ProvisioningActivationResult::Malformed;
  }

  std::uint8_t schedule_bytes[KeyMaterialLoader::kMaxMaterialSize]{};
  std::size_t schedule_size = 0;
  if (!read_payload(storage::RecordType::KeySchedule, schedule_bytes,
                    sizeof(schedule_bytes), schedule_size)) {
    log_result("provisioning_activation.device_material",
               ProvisioningActivationResult::MissingKeySchedule);
    return ProvisioningActivationResult::MissingKeySchedule;
  }
  const ProvisioningPayloadView schedule(schedule_bytes, schedule_size);
  if (!schedule.valid() ||
      schedule.kind() != ProvisioningPayloadKind::KeySchedule ||
      schedule.key_schedule_id() != device.key_schedule_id()) {
    log_result("provisioning_activation.device_material",
               ProvisioningActivationResult::KeyScheduleMismatch);
    return ProvisioningActivationResult::KeyScheduleMismatch;
  }
  if (schedule.region_profile() != device.region_profile() ||
      schedule.radio_profile() != device.radio_profile()) {
    log_result("provisioning_activation.device_material",
               ProvisioningActivationResult::RegionMismatch);
    return ProvisioningActivationResult::RegionMismatch;
  }

  RuntimeAuthRecord existing{};
  std::uint32_t existing_version = 0;
  if (read_authorization(existing, existing_version)) {
    if (existing_version > record_version) {
      // A later signed KeySchedule rotation may have advanced Authorization.
      // Retrying an old-but-identical DeviceMaterial must not roll it back.
      const auto result =
          existing.key_schedule_version == schedule.key_schedule_id()
              ? ProvisioningActivationResult::AlreadyCurrent
              : ProvisioningActivationResult::KeyScheduleMismatch;
      log_result("provisioning_activation.device_material", result);
      return result;
    }
    if (existing_version == record_version &&
        existing.key_schedule_version == schedule.key_schedule_id() &&
        existing.region_profile == device.region_profile()) {
      log_result("provisioning_activation.device_material",
                 ProvisioningActivationResult::AlreadyCurrent);
      return ProvisioningActivationResult::AlreadyCurrent;
    }
  }

  RuntimeAuthRecord auth{};
  auth.state = static_cast<std::uint8_t>(RuntimeAuthState::AuthOk);
  auth.region_profile = device.region_profile();
  auth.flags = 0;
  auth.valid_from_epoch = valid_from_epoch;
  auth.valid_until_epoch = valid_until_epoch;
  auth.key_schedule_version = schedule.key_schedule_id();

  if (!storage_.stage(storage::RecordType::Authorization, record_version,
                      reinterpret_cast<const std::uint8_t*>(&auth),
                      sizeof(auth)) ||
      !storage_.commit(storage::RecordType::Authorization)) {
    log_result("provisioning_activation.device_material",
               ProvisioningActivationResult::StorageFailure);
    return ProvisioningActivationResult::StorageFailure;
  }
  log_result("provisioning_activation.device_material",
             ProvisioningActivationResult::Activated);
  return ProvisioningActivationResult::Activated;
}

ProvisioningActivationResult
ProvisioningActivationService::activate_key_schedule(
    const ProvisioningPayloadView& schedule, std::uint32_t record_version) {
  if (!schedule.valid() ||
      schedule.kind() != ProvisioningPayloadKind::KeySchedule) {
    log_result("provisioning_activation.key_schedule",
               ProvisioningActivationResult::Malformed);
    return ProvisioningActivationResult::Malformed;
  }

  std::uint8_t device_bytes[KeyMaterialLoader::kMaxMaterialSize]{};
  std::size_t device_size = 0;
  if (!read_payload(storage::RecordType::DeviceMaterial, device_bytes,
                    sizeof(device_bytes), device_size)) {
    log_result("provisioning_activation.key_schedule",
               ProvisioningActivationResult::StagedOnly);
    return ProvisioningActivationResult::StagedOnly;
  }
  const ProvisioningPayloadView device(device_bytes, device_size);
  if (!device.valid() ||
      device.kind() != ProvisioningPayloadKind::DeviceMaterial) {
    log_result("provisioning_activation.key_schedule",
               ProvisioningActivationResult::Malformed);
    return ProvisioningActivationResult::Malformed;
  }
  if (schedule.region_profile() != device.region_profile() ||
      schedule.radio_profile() != device.radio_profile()) {
    log_result("provisioning_activation.key_schedule",
               ProvisioningActivationResult::RegionMismatch);
    return ProvisioningActivationResult::RegionMismatch;
  }

  RuntimeAuthRecord auth{};
  std::uint32_t auth_record_version = 0;
  if (!read_authorization(auth, auth_record_version)) {
    // DeviceMaterial may have been committed before its activation could
    // finish. The host must retry that same signed DeviceMaterial so its
    // original authorization validity window remains authenticated.
    log_result("provisioning_activation.key_schedule",
               ProvisioningActivationResult::StagedOnly);
    return ProvisioningActivationResult::StagedOnly;
  }
  if (auth.key_schedule_version == schedule.key_schedule_id() &&
      auth.region_profile == schedule.region_profile()) {
    log_result("provisioning_activation.key_schedule",
               ProvisioningActivationResult::AlreadyCurrent);
    return ProvisioningActivationResult::AlreadyCurrent;
  }
  if (record_version < auth_record_version) {
    log_result("provisioning_activation.key_schedule",
               ProvisioningActivationResult::StorageFailure);
    return ProvisioningActivationResult::StorageFailure;
  }

  auth.key_schedule_version = schedule.key_schedule_id();
  auth.region_profile = schedule.region_profile();
  if (!storage_.stage(storage::RecordType::Authorization, record_version,
                      reinterpret_cast<const std::uint8_t*>(&auth),
                      sizeof(auth)) ||
      !storage_.commit(storage::RecordType::Authorization)) {
    log_result("provisioning_activation.key_schedule",
               ProvisioningActivationResult::StorageFailure);
    return ProvisioningActivationResult::StorageFailure;
  }
  log_result("provisioning_activation.key_schedule",
             ProvisioningActivationResult::Activated);
  return ProvisioningActivationResult::Activated;
}

}  // namespace ihere::security
