#include "ihere/security/runtime_auth_store.hpp"
#include <cstring>

namespace ihere::security {
RuntimeAuthState StoredRuntimeAuth::evaluate(std::uint32_t trusted_epoch) {
  RuntimeAuthRecord record{};
  std::size_t written = 0;
  if (!storage_.read(storage::RecordType::Authorization,
                     reinterpret_cast<std::uint8_t*>(&record), sizeof(record), written) ||
      written != sizeof(record) || record.magic != RuntimeAuthRecord::kMagic) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Warn, diagnostics::LogCategory::Auth,
                     "auth.evaluate.unprovisioned");
    }
    return RuntimeAuthState::Unprovisioned;
  }
  auto state = static_cast<RuntimeAuthState>(record.state);
  if (state == RuntimeAuthState::AuthOk &&
      (trusted_epoch < record.valid_from_epoch || trusted_epoch > record.valid_until_epoch)) {
    state = RuntimeAuthState::Limited;
  }
  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Auth,
                   "auth.evaluate");
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Auth,
                       "auth_state", static_cast<std::uint8_t>(state));
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Auth,
                       "auth_region_profile", record.region_profile);
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Auth,
                       "auth_valid_from", record.valid_from_epoch);
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Auth,
                       "auth_valid_until", record.valid_until_epoch);
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Auth,
                       "auth_key_schedule_version", record.key_schedule_version);
  }
  return state;
}

bool KeyMaterialLoader::load(storage::RecordType type, std::uint8_t* out,
                             std::size_t capacity, std::size_t& written,
                             std::uint32_t& version) const {
  written = 0;
  version = 0;
  const auto st = storage_.status(type);
  if (!st.valid || out == nullptr || capacity < st.length) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "key_material.load.failed");
      logger_->field_u32(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                         "key_material_type", static_cast<std::uint8_t>(type));
    }
    return false;
  }
  if (!storage_.read(type, out, capacity, written)) return false;
  version = st.version;
  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                   "key_material.load.ok");
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                       "key_material_version", version);
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                       "key_material_size", static_cast<std::uint32_t>(written));
  }
  return true;
}
}  // namespace ihere::security
