#include <array>
#include <cassert>
#include <cstring>
#include "MioHereMaintenanceFramer.h"
#include "MioHereInstallDigest.h"
#include "ihere/storage/flash_key_storage.hpp"
#include "ihere/security/ed25519_manifest_verifier.hpp"
#include "ihere/security/manifest_install_service.hpp"
#include "ihere/security/provisioning_activation_service.hpp"
#include "ihere/security/runtime_auth_store.hpp"
#include "ihere/security/verified_issuance_storage.hpp"
#include "ihere/security/sha256_hmac.hpp"
#include "ihere/security/issuance_state.hpp"
#include "ihere/security/recovery_bundle.hpp"
#include "issuance_test_vectors.h"

using namespace ihere;
void test_private_tag_protocol();
void test_recovery_receiver();
void test_business_settings();
class MemoryFlash : public storage::FlashBlockDevice {
 public:
  std::array<std::uint8_t, 32768> data;
  bool fail_program = false;
  int programs_until_failure = -1;
  bool tear_failed_program = false;
  MemoryFlash() { data.fill(255); }
  std::size_t size() const override { return data.size(); }
  std::size_t erase_block_size() const override { return 4096; }
  bool range(std::size_t p, std::size_t n) const { return p <= data.size() && n <= data.size()-p; }
  bool read(std::size_t p, std::uint8_t* out, std::size_t n) const override {
    if (!range(p,n)) return false; std::memcpy(out,data.data()+p,n); return true;
  }
  bool erase(std::size_t p, std::size_t n) override {
    if (!range(p,n) || p%4096 || n%4096) return false;
    std::memset(data.data()+p,255,n); return true;
  }
  bool program(std::size_t p, const std::uint8_t* in, std::size_t n) override {
    if (!range(p,n) || fail_program) return false;
    for (std::size_t i=0;i<n;i++) if ((data[p+i] & in[i]) != in[i]) return false;
    if(programs_until_failure==0){
      if(tear_failed_program)std::memcpy(data.data()+p,in,n/2);
      return false;
    }
    if(programs_until_failure>0)--programs_until_failure;
    std::memcpy(data.data()+p,in,n); return true;
  }
};

int main() {
  test_private_tag_protocol();
  test_recovery_receiver();
  test_business_settings();
  // Interrupt each data/commit-marker write in a three-record rollover
  // restoration, reboot from those bytes, then retry the signed bundle.
  // Includes torn writes and Authorization being the last derived record.
  for(bool torn:{false,true})for(int failure=0;failure<10;failure++){
    MemoryFlash flash;
    flash.programs_until_failure=failure;flash.tear_failed_program=torn;
    {
      storage::FlashKeyStorage raw(flash);security::Ed25519VerificationWorkspace work;
      security::VerifiedIssuanceStorage store(raw,test_public_key,"0011223344556677",work);
      const bool installed=security::install_recovery_bundle(store,"0011223344556677",
          recovery_overlap,sizeof(recovery_overlap),1800000000);
      assert(installed==(failure>=8));
      if(installed)assert(security::evaluate_issuance(store,true,1800000000)==security::IssuanceState::Ready);
    }
    flash.programs_until_failure=-1;
    storage::FlashKeyStorage rebooted(flash);rebooted.recover();
    security::Ed25519VerificationWorkspace work;
    security::VerifiedIssuanceStorage store(rebooted,test_public_key,"0011223344556677",work);
    assert(security::install_recovery_bundle(store,"0011223344556677",recovery_overlap,sizeof(recovery_overlap),1800000001));
    assert(security::evaluate_issuance(store,true,1800000001)==security::IssuanceState::Ready);
    std::uint8_t previous[72]{};
    assert(store.previous_schedule(1800000001,previous)&&previous[28]==1);
  }
  {
    MemoryFlash flash;storage::FlashKeyStorage raw(flash);security::Ed25519VerificationWorkspace work;
    security::VerifiedIssuanceStorage store(raw,test_public_key,"0011223344556677",work);
    assert(security::install_recovery_bundle(store,"0011223344556677",recovery_overlap,sizeof(recovery_overlap),1800000000));
    assert(security::evaluate_issuance(store,true,1800000000)==security::IssuanceState::Ready);
    std::uint8_t previous[72]{};
    assert(store.previous_schedule(1800000000,previous)&&previous[28]==1);
    // A same-package retry skips the historical entry, never rolls back current.
    assert(security::install_recovery_bundle(store,"0011223344556677",recovery_overlap,sizeof(recovery_overlap),1800000001));
    assert(store.previous_schedule(1800000001,previous));
  }
  {
    MemoryFlash flash;storage::FlashKeyStorage raw(flash);security::Ed25519VerificationWorkspace work;
    security::VerifiedIssuanceStorage store(raw,test_public_key,"0011223344556677",work);
    auto bad=std::array<std::uint8_t,sizeof(recovery_plain)>{};
    std::memcpy(bad.data(),recovery_plain,bad.size());bad.back()^=1;
    const auto before=flash.data;
    assert(!security::install_recovery_bundle(store,"0011223344556677",bad.data(),bad.size(),1800000000));
    assert(before==flash.data); // no first-record write when the second signature is wrong
    assert(!security::install_recovery_bundle(store,"0011223344556678",recovery_plain,sizeof(recovery_plain),1800000000));
    assert(before==flash.data);
    assert(security::install_recovery_bundle(store,"0011223344556677",recovery_plain,sizeof(recovery_plain),1800000000));
    assert(security::evaluate_issuance(store,true,1800000000)==security::IssuanceState::Ready);
    const auto committed=flash.data;
    assert(security::install_recovery_bundle(store,"0011223344556677",recovery_plain,sizeof(recovery_plain),1800000000));
    assert(committed==flash.data);
    assert(store.install(storage::RecordType::KeySchedule,rotated_schedule_manifest,
      sizeof(rotated_schedule_manifest),1800000000)==security::ManifestInstallResult::Installed);
    std::uint8_t previous[72]{};
    assert(store.previous_schedule(1800000000,previous)&&previous[28]==1);
    raw.recover();store.refresh();
    assert(store.previous_schedule(1800000001,previous));
    assert(!store.previous_schedule(1799999999,previous));
    assert(!store.previous_schedule(1800000000+security::VerifiedIssuanceStorage::kScheduleOverlapSeconds,previous));
  }
  struct TestFrame { std::array<std::uint8_t,526> bytes{}; std::size_t size{0}; };
  auto packet=[](std::uint8_t command,const std::uint8_t* payload,std::size_t size) {
    TestFrame frame;
    const std::uint8_t header[8]={0x43,0x4d,0x48,0x49,1,command,
        static_cast<std::uint8_t>(size),static_cast<std::uint8_t>(size>>8)};
    std::memcpy(frame.bytes.data(),header,8);
    if(size)std::memcpy(frame.bytes.data()+8,payload,size);
    const auto crc=storage::KeyRecordCodec::crc32(frame.bytes.data(),8+size);
    for(int i=0;i<4;i++)frame.bytes[8+size+i]=static_cast<std::uint8_t>(crc>>(8*i));
    frame.size=12+size;return frame;
  };
  MioHereMaintenanceFramer framer;
  const auto identify=packet(4,nullptr,0);
  int completed=0;
  for(std::size_t i=0;i<identify.size;i++)if(framer.feed(identify.bytes[i]))completed++;
  assert(completed==1 && framer.command()==4 && framer.length()==0);
  framer.reset();
  auto broken=identify;broken.bytes[broken.size-1]^=1;
  for(std::size_t i=0;i<broken.size;i++)assert(!framer.feed(broken.bytes[i]));
  assert(!framer.collecting());
  const std::uint8_t oversized[8]={0x43,0x4d,0x48,0x49,1,3,255,255};
  for(auto b:oversized)assert(!framer.feed(b));
  assert(!framer.collecting());
  std::array<std::uint8_t,2+sizeof(device_manifest)> install_payload{};
  std::memcpy(install_payload.data()+2,device_manifest,sizeof(device_manifest));
  const auto wire=packet(3,install_payload.data(),install_payload.size());
  for(std::size_t i=0;i<wire.size;i++) {
    const bool done=framer.feed(wire.bytes[i]);
    assert(done==(i+1==wire.size));
  }
  assert(framer.command()==3 && framer.length()==install_payload.size());
  assert(std::memcmp(framer.payload(),install_payload.data(),install_payload.size())==0);
  framer.reset();
  constexpr auto device = storage::RecordType::DeviceMaterial;
  constexpr auto schedule = storage::RecordType::KeySchedule;
  constexpr auto installed = security::ManifestInstallResult::Installed;
  constexpr auto rejected = security::ManifestInstallResult::VerifyRejected;
  constexpr std::uint32_t now = 1800000000;
  MemoryFlash flash;
  storage::FlashKeyStorage store(flash);
  security::Ed25519VerificationWorkspace work;
  security::Ed25519ManifestVerifier verifier(test_public_key,0,now,0,work);
  security::ManifestInstallService installer(verifier,store);
  security::ProvisioningActivationService activation(store);
  security::StoredRuntimeAuth auth(store);
  assert(!store.status(device).valid);
  assert(auth.evaluate(now) == RuntimeAuthState::Unprovisioned);
  assert(installer.install(schedule,2,schedule_manifest,sizeof(schedule_manifest),"0011223344556677") == installed);
  std::array<std::uint8_t,256> bytes{}; std::size_t size=0;
  assert(store.read(schedule,bytes.data(),bytes.size(),size));
  assert(activation.activate_key_schedule(security::ProvisioningPayloadView(bytes.data(),size),2) == security::ProvisioningActivationResult::StagedOnly);
  assert(installer.install(device,2,device_manifest,sizeof(device_manifest),"0011223344556677") == installed);
  assert(store.read(device,bytes.data(),bytes.size(),size));
  assert(activation.activate_device_material(security::ProvisioningPayloadView(bytes.data(),size),2,1700000000,2000000000) == security::ProvisioningActivationResult::Activated);
  assert(auth.evaluate(now) == RuntimeAuthState::AuthOk);
  const auto stable = flash.data;
  assert(installer.install(device,2,device_manifest,sizeof(device_manifest),"8899AABBCCDDEEFF") == rejected);
  assert(installer.install(device,1,older_device_manifest,sizeof(older_device_manifest),"0011223344556677") == rejected);
  assert(installer.install(device,2,conflicting_device_manifest,sizeof(conflicting_device_manifest),"0011223344556677") == rejected);
  assert(installer.install(device,2,bad_hash_manifest,sizeof(bad_hash_manifest),"0011223344556677") == rejected);
  auto corrupt = std::array<std::uint8_t,sizeof(device_manifest)>{};
  std::memcpy(corrupt.data(),device_manifest,corrupt.size()); corrupt.back() ^= 1;
  assert(installer.install(device,2,corrupt.data(),corrupt.size(),"0011223344556677") == rejected);
  assert(flash.data == stable);
  assert(installer.install(device,2,device_manifest,sizeof(device_manifest),"0011223344556677") == installed);
  assert(flash.data == stable); // retry is idempotent, no flash writes
  flash.fail_program=true;
  assert(!store.stage(device,3,bytes.data(),size));
  flash.fail_program=false;
  storage::FlashKeyStorage reopened(flash); reopened.recover();
  assert(reopened.status(device).version == 2);
  assert(reopened.read(device,bytes.data(),bytes.size(),size));
  assert(security::ProvisioningPayloadView(bytes.data(),size).targets_hardware("0011223344556677"));
  assert(auth.evaluate(2100000000) != RuntimeAuthState::AuthOk);

  // The production adapter persists complete signatures and rechecks on boot.
  MemoryFlash signed_flash;
  storage::FlashKeyStorage signed_backing(signed_flash);
  security::VerifiedIssuanceStorage verified(signed_backing,test_public_key,"0011223344556677",work);
  // A blank device cannot acknowledge a manifest it has not stored.
  InstallDigest empty_receipt;
  assert(!empty_receipt.verify(signed_backing,device,device_manifest,sizeof(device_manifest)));
  assert(!verified.status(device).valid && !verified.status(schedule).valid);
  assert(security::evaluate_issuance(verified,false,0)==security::IssuanceState::RecoveryRequired);
  assert(verified.install(schedule,schedule_manifest,sizeof(schedule_manifest),now)==installed);
  assert(verified.install(device,device_manifest,sizeof(device_manifest),now)==installed);
  assert(signed_backing.status(device).length==sizeof(device_manifest));
  assert(verified.status(device).length==128);
  InstallDigest receipt;
  assert(receipt.verify(signed_backing,device,device_manifest,sizeof(device_manifest)));
  assert(!std::memcmp(receipt.manifest,device_manifest_sha,32));
  assert(!std::memcmp(receipt.payload,device_manifest+20,32));
  assert(receipt.verify(signed_backing,schedule,schedule_manifest,sizeof(schedule_manifest)));
  assert(!std::memcmp(receipt.manifest,schedule_manifest_sha,32));
  assert(!std::memcmp(receipt.payload,schedule_manifest+20,32));
  assert(!receipt.verify(signed_backing,device,conflicting_device_manifest,sizeof(device_manifest)));
  assert(!receipt.verify(signed_backing,schedule,device_manifest,sizeof(device_manifest)));
  assert(!receipt.verify(signed_backing,schedule,schedule_manifest,sizeof(schedule_manifest)-1));
  for(auto byte:receipt.manifest) assert(!byte);
  for(auto byte:receipt.payload) assert(!byte);
  assert(security::evaluate_issuance(verified,true,now)==security::IssuanceState::RecoveryRequired);
  security::ProvisioningActivationService signed_activation(verified);
  assert(verified.read(device,bytes.data(),bytes.size(),size));
  assert(signed_activation.activate_device_material(security::ProvisioningPayloadView(bytes.data(),size),
      2,1700000000,2000000000)==security::ProvisioningActivationResult::Activated);
  assert(security::evaluate_issuance(verified,false,0)==security::IssuanceState::PhoneTimeRequired);
  assert(!security::needs_issuance_recovery(security::evaluate_issuance(verified,false,0)));
  assert(security::evaluate_issuance(verified,true,now)==security::IssuanceState::Ready);
  // Retry both signed records after a lost receipt. A fresh read must return
  // the original digests without requiring a new flash write.
  const auto signed_retry_snapshot = signed_flash.data;
  signed_flash.fail_program=true;
  assert(verified.install(schedule,schedule_manifest,sizeof(schedule_manifest),now)==installed);
  assert(verified.read(schedule,bytes.data(),bytes.size(),size));
  assert(signed_activation.activate_key_schedule(security::ProvisioningPayloadView(bytes.data(),size),2)
      ==security::ProvisioningActivationResult::AlreadyCurrent);
  assert(receipt.verify(signed_backing,schedule,schedule_manifest,sizeof(schedule_manifest)));
  assert(!std::memcmp(receipt.manifest,schedule_manifest_sha,32));
  assert(!std::memcmp(receipt.payload,schedule_manifest+20,32));
  assert(verified.install(device,device_manifest,sizeof(device_manifest),now)==installed);
  assert(verified.read(device,bytes.data(),bytes.size(),size));
  assert(signed_activation.activate_device_material(security::ProvisioningPayloadView(bytes.data(),size),
      2,1700000000,2000000000)==security::ProvisioningActivationResult::AlreadyCurrent);
  assert(receipt.verify(signed_backing,device,device_manifest,sizeof(device_manifest)));
  assert(!std::memcmp(receipt.manifest,device_manifest_sha,32));
  assert(!std::memcmp(receipt.payload,device_manifest+20,32));
  signed_flash.fail_program=false;
  assert(signed_retry_snapshot==signed_flash.data);
  security::RuntimeAuthRecord forged_auth{};std::size_t auth_size=0;
  assert(signed_backing.read(storage::RecordType::Authorization,reinterpret_cast<std::uint8_t*>(&forged_auth),sizeof(forged_auth),auth_size));
  assert(signed_backing.stage(storage::RecordType::Authorization,0xffffffffu,reinterpret_cast<std::uint8_t*>(&forged_auth),sizeof(forged_auth)));
  assert(signed_backing.commit(storage::RecordType::Authorization));
  assert(!verified.status(storage::RecordType::Authorization).valid);
  assert(verified.read(device,bytes.data(),bytes.size(),size));
  assert(signed_activation.activate_device_material(security::ProvisioningPayloadView(bytes.data(),size),
      2,1700000000,2000000000)==security::ProvisioningActivationResult::Activated);
  assert(security::evaluate_issuance(verified,true,now)==security::IssuanceState::Ready);
  assert(security::evaluate_issuance(verified,true,now,2,1)==security::IssuanceState::RecoveryRequired);
  assert(security::evaluate_issuance(verified,true,2100000000)==security::IssuanceState::Expired);
  security::VerifiedIssuanceStorage rebooted(signed_backing,test_public_key,"0011223344556677",work);
  assert(rebooted.material_valid(device) && rebooted.material_valid(schedule));
  assert(rebooted.valid_from(device)==1700000000);
  assert(rebooted.valid_until(device)==2000000000);
  assert(rebooted.install(device,older_device_manifest,sizeof(older_device_manifest),now)==rejected);
  assert(rebooted.install(device,conflicting_device_manifest,sizeof(conflicting_device_manifest),now)==rejected);
  const auto before_retry=signed_flash.data;
  assert(rebooted.install(device,device_manifest,sizeof(device_manifest),now)==installed);
  assert(signed_flash.data==before_retry);
  security::VerifiedIssuanceStorage wrong_board(signed_backing,test_public_key,"8899AABBCCDDEEFF",work);
  assert(!wrong_board.material_valid(device) && !wrong_board.material_valid(schedule));
  // A different firmware can recompute CRC but cannot forge the issuer signature.
  auto fake=std::array<std::uint8_t,sizeof(device_manifest)>{};
  std::memcpy(fake.data(),device_manifest,fake.size());fake[54+32]^=1;
  fake[8]=3; // match the backing version; recompute the public payload hash too
  security::Sha256::digest(fake.data()+54,128,fake.data()+20);
  assert(signed_backing.stage(device,3,fake.data(),fake.size()));
  assert(signed_backing.commit(device));
  security::VerifiedIssuanceStorage attacked(signed_backing,test_public_key,"0011223344556677",work);
  assert(!attacked.material_valid(device));
  assert(security::needs_issuance_recovery(security::evaluate_issuance(attacked,true,now)));
  // Nor may a bare payload replace a signed envelope after a reboot.
  assert(signed_backing.stage(device,4,bytes.data(),size));
  assert(signed_backing.commit(device));
  attacked.refresh();assert(!attacked.material_valid(device));
  assert(signed_backing.stage(device,0xffffffff,bytes.data(),size));
  assert(signed_backing.commit(device));attacked.refresh();
  assert(!attacked.material_valid(device));
  assert(attacked.install(device,device_manifest,sizeof(device_manifest),now)==security::ManifestInstallResult::Installed);
  assert(attacked.material_valid(device));
}
