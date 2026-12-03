#pragma once
#include <array>
#include "ihere/storage/key_storage.hpp"
#include "ihere/security/ed25519_manifest_verifier.hpp"
#include "ihere/security/manifest_install_service.hpp"

namespace ihere::security {

// Persist complete signatures. Payload+CRC alone cannot prove issuance after
// another firmware has written the same flash region.
class VerifiedIssuanceStorage final : public storage::KeyStorage {
 public:
  static constexpr std::size_t kEnvelopeCapacity = 512;
  VerifiedIssuanceStorage(storage::KeyStorage& backing, const std::uint8_t public_key[32],
                         const char* hardware_uid, Ed25519VerificationWorkspace& workspace);
  void refresh();
  bool material_valid(storage::RecordType type) const;
  std::uint32_t valid_from(storage::RecordType type) const;
  std::uint32_t valid_until(storage::RecordType type) const;
  ManifestInstallResult install(storage::RecordType type, const std::uint8_t* manifest,
                               std::size_t size, std::uint32_t trusted_epoch);
  bool can_install(storage::RecordType type,const std::uint8_t* manifest,
                   std::size_t size,std::uint32_t trusted_epoch,bool historical=false);
  static constexpr std::uint32_t kScheduleOverlapSeconds=7*24*60*60;
  bool previous_schedule(std::uint32_t epoch,std::uint8_t out[72]);

  storage::RecordStatus status(storage::RecordType type) const override;
  bool read(storage::RecordType type, std::uint8_t* out, std::size_t capacity,
            std::size_t& written) const override;
  bool stage(storage::RecordType type, std::uint32_t version,
             const std::uint8_t* data, std::size_t size) override;
  bool commit(storage::RecordType type) override;
  void recover() override;

 private:
  struct Material {
    bool valid{false};
    std::uint32_t version{0}, from{0}, until{0};
    std::size_t size{0};
    std::array<std::uint8_t,256> payload{};
  };
  static int index(storage::RecordType type);
  bool authorization_valid(const std::uint8_t* data,std::size_t size,std::uint32_t version) const;
  storage::KeyStorage& backing_;
  std::array<std::uint8_t,32> public_key_{};
  std::array<char,17> uid_{};
  Ed25519VerificationWorkspace& workspace_;
  std::array<Material,2> material_{};
  std::array<std::uint8_t,kEnvelopeCapacity> scratch_{}, pending_{};
  std::size_t pending_size_{0};
  storage::RecordType pending_type_{storage::RecordType::ProductSettings};
};
}
