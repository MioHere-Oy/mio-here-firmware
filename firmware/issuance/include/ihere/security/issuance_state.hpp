#pragma once
#include "ihere/security/verified_issuance_storage.hpp"

namespace ihere::security {
enum class IssuanceState : std::uint8_t {
  RecoveryRequired = 0, PhoneTimeRequired = 1, Ready = 2, Expired = 3
};
IssuanceState evaluate_issuance(const VerifiedIssuanceStorage& storage,
                              bool phone_time_known, std::uint32_t now,
                              std::uint8_t expected_region = 0,
                              std::uint8_t expected_radio_profile = 0);
inline bool needs_issuance_recovery(IssuanceState state) {
  return state==IssuanceState::RecoveryRequired || state==IssuanceState::Expired;
}
}
