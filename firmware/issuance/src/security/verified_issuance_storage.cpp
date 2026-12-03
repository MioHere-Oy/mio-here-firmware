#include "ihere/security/verified_issuance_storage.hpp"
#include "ihere/security/provisioning_payload.hpp"
#include "ihere/security/runtime_auth_store.hpp"
#include <cstring>

namespace ihere::security {
namespace {
std::uint32_t u32(const std::uint8_t* p) {
  return std::uint32_t(p[0]) | std::uint32_t(p[1])<<8 |
         std::uint32_t(p[2])<<16 | std::uint32_t(p[3])<<24;
}
}
int VerifiedIssuanceStorage::index(storage::RecordType type) {
  if (type==storage::RecordType::DeviceMaterial) return 0;
  if (type==storage::RecordType::KeySchedule) return 1;
  return -1;
}
VerifiedIssuanceStorage::VerifiedIssuanceStorage(storage::KeyStorage& backing,
    const std::uint8_t public_key[32], const char* uid,
    Ed25519VerificationWorkspace& workspace)
    : backing_(backing), workspace_(workspace) {
  if (public_key) std::memcpy(public_key_.data(),public_key,32);
  if (uid && std::strlen(uid)==16) std::memcpy(uid_.data(),uid,16);
  refresh();
}
void VerifiedIssuanceStorage::refresh() {
  for (int i=0;i<2;i++) {
    material_[i]=Material{};
    const auto type=static_cast<storage::RecordType>(i);
    const auto st=backing_.status(type);
    std::size_t size=0;
    if (!st.valid || st.length>scratch_.size() ||
        !backing_.read(type,scratch_.data(),scratch_.size(),size) || size<118) continue;
    std::uint8_t scope=0; std::uint32_t version=0;
    const std::uint8_t* payload=nullptr; std::size_t length=0;
    if (!ManifestInstallService::read_compact_manifest_metadata(scratch_.data(),size,
        scope,version,payload,length) || version!=st.version || version==0 ||
        scope!=(i==0?1:2) || length>material_[i].payload.size()) continue;
    const auto from=u32(scratch_.data()+12), until=u32(scratch_.data()+16);
    if (from>until) continue;
    // Verify signature/structure at a point inside the signed interval. Actual
    // current-time admission is checked separately using trusted phone time.
    Ed25519ManifestVerifier verifier(public_key_.data(),1,from,scope,workspace_);
    if (verifier.verify(scratch_.data(),size)!=ManifestRejectReason::None) continue;
    const ProvisioningPayloadView view(payload,length);
    if (!view.matches_record_type(type) || !view.targets_hardware(uid_.data())) continue;
    auto& m=material_[i]; m.valid=true; m.version=version; m.from=from;
    m.until=until; m.size=length; std::memcpy(m.payload.data(),payload,length);
  }
  std::memset(scratch_.data(),0,scratch_.size());
}
bool VerifiedIssuanceStorage::material_valid(storage::RecordType type) const {
  const auto i=index(type); return i>=0 && material_[i].valid;
}
std::uint32_t VerifiedIssuanceStorage::valid_from(storage::RecordType type) const {
  const auto i=index(type); return i>=0 && material_[i].valid?material_[i].from:0;
}
std::uint32_t VerifiedIssuanceStorage::valid_until(storage::RecordType type) const {
  const auto i=index(type); return i>=0 && material_[i].valid?material_[i].until:0;
}
storage::RecordStatus VerifiedIssuanceStorage::status(storage::RecordType type) const {
  const auto i=index(type);
  if(type==storage::RecordType::Authorization) {
    const auto st=backing_.status(type);std::uint8_t bytes[sizeof(RuntimeAuthRecord)]{};std::size_t size=0;
    if(!st.valid||!backing_.read(type,bytes,sizeof(bytes),size)||!authorization_valid(bytes,size,st.version))return {false,0,0};
    return st;
  }
  if (i<0) return backing_.status(type);
  const auto& m=material_[i]; return {m.valid,m.valid?m.version:0,m.valid?m.size:0};
}
bool VerifiedIssuanceStorage::read(storage::RecordType type, std::uint8_t* out,
    std::size_t capacity, std::size_t& written) const {
  written=0; const auto i=index(type);
  if (i<0) {
    if(type==storage::RecordType::Authorization&&!status(type).valid)return false;
    return backing_.read(type,out,capacity,written);
  }
  const auto& m=material_[i];
  if (!m.valid || !out || capacity<m.size) return false;
  std::memcpy(out,m.payload.data(),m.size); written=m.size; return true;
}
bool VerifiedIssuanceStorage::can_install(storage::RecordType type,
    const std::uint8_t* manifest,std::size_t size,std::uint32_t epoch,bool historical) {
  const auto i=index(type);
  if(i<0||!manifest||size>kEnvelopeCapacity)return false;
  std::uint8_t scope=0;std::uint32_t version=0;const std::uint8_t* payload=nullptr;std::size_t length=0;
  if(!ManifestInstallService::read_compact_manifest_metadata(manifest,size,scope,version,payload,length)||
      scope!=(i==0?1:2))return false;
  Ed25519ManifestVerifier verifier(public_key_.data(),1,epoch,scope,workspace_);
  if(verifier.verify(manifest,size)!=ManifestRejectReason::None)return false;
  const ProvisioningPayloadView view(payload,length);
  if(!view.matches_record_type(type)||!view.targets_hardware(uid_.data()))return false;
  if(historical)return type==storage::RecordType::KeySchedule;
  const auto& current=material_[i];
  return !current.valid||version>current.version||
      (version==current.version&&length==current.size&&std::memcmp(payload,current.payload.data(),length)==0);
}
bool VerifiedIssuanceStorage::previous_schedule(std::uint32_t epoch,std::uint8_t out[72]) {
  if(!out||!material_[1].valid)return false;
  const auto& current=material_[1];
  const ProvisioningPayloadView current_view(current.payload.data(),current.size);
  const auto started=current_view.schedule_valid_from();
  if(epoch<started||epoch-started>=kScheduleOverlapSeconds)return false;
  std::size_t size=0;std::uint32_t stored_version=0;
  if(!backing_.read_previous_schedule(scratch_.data(),scratch_.size(),size,stored_version))return false;
  std::uint8_t scope=0;std::uint32_t version=0;const std::uint8_t* payload=nullptr;std::size_t length=0;
  bool ok=false;
  if(ManifestInstallService::read_compact_manifest_metadata(scratch_.data(),size,scope,version,payload,length)&&
      scope==2&&version==stored_version&&version>0&&version<current.version&&length==72){
    Ed25519ManifestVerifier verifier(public_key_.data(),1,epoch,2,workspace_);
    const ProvisioningPayloadView previous(payload,length);
    ok=verifier.verify(scratch_.data(),size)==ManifestRejectReason::None&&previous.matches_record_type(storage::RecordType::KeySchedule)&&
        previous.targets_hardware(uid_.data())&&previous.key_schedule_id()<current_view.key_schedule_id()&&
        previous.region_profile()==current_view.region_profile()&&previous.radio_profile()==current_view.radio_profile()&&
        epoch>=previous.schedule_valid_from()&&epoch<=previous.schedule_valid_until();
    if(ok)std::memcpy(out,payload,72);
  }
  std::memset(scratch_.data(),0,scratch_.size());return ok;
}
ManifestInstallResult VerifiedIssuanceStorage::install(storage::RecordType type,
    const std::uint8_t* manifest, std::size_t size, std::uint32_t epoch) {
  const auto i=index(type);
  if (i<0 || !manifest || size>pending_.size()) return ManifestInstallResult::VerifyRejected;
  std::uint8_t scope=0; std::uint32_t version=0;
  const std::uint8_t* payload=nullptr; std::size_t length=0;
  if (!ManifestInstallService::read_compact_manifest_metadata(manifest,size,scope,version,payload,length) ||
      scope!=(i==0?1:2) || !ProvisioningPayloadView(payload,length).matches_record_type(type))
    return ManifestInstallResult::VerifyRejected;
  std::memcpy(pending_.data(),manifest,size); pending_size_=size; pending_type_=type;
  Ed25519ManifestVerifier verifier(public_key_.data(),1,epoch,i==0?1:2,workspace_);
  ManifestInstallService installer(verifier,*this);
  const auto result=installer.install(type,0,pending_.data(),size,uid_.data());
  pending_size_=0; pending_type_=storage::RecordType::ProductSettings;
  std::memset(pending_.data(),0,pending_.size()); return result;
}
bool VerifiedIssuanceStorage::stage(storage::RecordType type, std::uint32_t version,
    const std::uint8_t* data, std::size_t size) {
  if (index(type)<0) {
    if (type!=storage::RecordType::Authorization || !authorization_valid(data,size,version)) return false;
    const auto old=backing_.status(type);
    if(old.valid&&!status(type).valid&&!backing_.reset_derived_authorization())return false;
    return backing_.stage(type,version,data,size);
  }
  if (type!=pending_type_ || pending_size_<118) return false;
  std::uint8_t scope=0; std::uint32_t signed_version=0;
  const std::uint8_t* payload=nullptr; std::size_t length=0;
  if (!ManifestInstallService::read_compact_manifest_metadata(pending_.data(),pending_size_,
      scope,signed_version,payload,length) || signed_version!=version ||
      length!=size || !data || std::memcmp(data,payload,size)!=0) return false;
  // Raw CRC/version fields written by another firmware have no authority.
  // Only after the installer verified the replacement issuer signature may
  // invalid raw slots be discarded; valid signed newer records keep rollback.
  if(!material_valid(type)&&backing_.status(type).valid&&
      !backing_.discard_unverified_material(type))return false;
  return backing_.stage(type,version,pending_.data(),pending_size_);
}
bool VerifiedIssuanceStorage::commit(storage::RecordType type) {
  if (!backing_.commit(type)) return false;
  if (index(type)>=0) refresh();
  return true;
}
void VerifiedIssuanceStorage::recover() { backing_.recover(); refresh(); }
bool VerifiedIssuanceStorage::authorization_valid(const std::uint8_t* data,std::size_t size,std::uint32_t version) const {
  if(!data||size!=sizeof(RuntimeAuthRecord)||!material_[0].valid||!material_[1].valid)return false;
  const auto newest=material_[0].version>material_[1].version?material_[0].version:material_[1].version;
  if(version<material_[0].version||version>newest)return false;
  RuntimeAuthRecord record{};std::memcpy(&record,data,size);
  const ProvisioningPayloadView device(material_[0].payload.data(),material_[0].size),
      schedule(material_[1].payload.data(),material_[1].size);
  return record.magic==RuntimeAuthRecord::kMagic&&record.state==static_cast<std::uint8_t>(RuntimeAuthState::AuthOk)&&
      record.region_profile==device.region_profile()&&
      record.valid_from_epoch==material_[0].from&&record.valid_until_epoch==material_[0].until;
}
}
