#pragma once
#include "ihere/security/verified_issuance_storage.hpp"
namespace ihere::security {
// Checks the entire bundle before its first flash mutation. Power interruption
// can leave the first signed record installed; a fresh restore can resume it.
bool install_recovery_bundle(VerifiedIssuanceStorage& storage,const char* uid,
    const std::uint8_t* bytes,std::size_t size,std::uint32_t epoch);
}
