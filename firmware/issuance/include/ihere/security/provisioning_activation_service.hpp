#pragma once

#include <cstdint>

#include "ihere/diagnostics/logger.hpp"
#include "ihere/security/provisioning_payload.hpp"
#include "ihere/security/runtime_auth_store.hpp"
#include "ihere/storage/key_storage.hpp"

namespace ihere::security {

enum class ProvisioningActivationResult : std::uint8_t {
  Activated,
  AlreadyCurrent,
  StagedOnly,
  Malformed,
  MissingKeySchedule,
  KeyScheduleMismatch,
  RegionMismatch,
  StorageFailure
};

// Domain service that turns independently verified DeviceMaterial and
// KeySchedule records into one operational authorization state. Manifest
// verification and persistence remain separate concerns; this service owns
// only cross-record invariants and derived Authorization updates.
class ProvisioningActivationService final {
 public:
  ProvisioningActivationService(storage::KeyStorage& storage,
                                diagnostics::Logger* logger = nullptr)
      : storage_(storage), logger_(logger) {}

  ProvisioningActivationResult activate_device_material(
      const ProvisioningPayloadView& device, std::uint32_t record_version,
      std::uint32_t valid_from_epoch, std::uint32_t valid_until_epoch);

  ProvisioningActivationResult activate_key_schedule(
      const ProvisioningPayloadView& schedule, std::uint32_t record_version);

  static bool succeeded(ProvisioningActivationResult result) {
    return result == ProvisioningActivationResult::Activated ||
           result == ProvisioningActivationResult::AlreadyCurrent ||
           result == ProvisioningActivationResult::StagedOnly;
  }

 private:
  bool read_authorization(RuntimeAuthRecord& record,
                          std::uint32_t& record_version) const;
  bool read_payload(storage::RecordType type, std::uint8_t* out,
                    std::size_t capacity, std::size_t& written) const;
  void log_result(const char* operation,
                  ProvisioningActivationResult result) const;

  storage::KeyStorage& storage_;
  diagnostics::Logger* logger_{nullptr};
};

}  // namespace ihere::security
