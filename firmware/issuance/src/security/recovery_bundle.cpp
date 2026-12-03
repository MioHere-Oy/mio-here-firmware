#include "ihere/security/recovery_bundle.hpp"
#include "ihere/security/provisioning_activation_service.hpp"
#include <cstring>
namespace ihere::security {
namespace {
std::uint32_t u32(const std::uint8_t* p){return std::uint32_t(p[0])|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;}
}
bool install_recovery_bundle(VerifiedIssuanceStorage& storage,const char* uid,
    const std::uint8_t* bytes,std::size_t size,std::uint32_t epoch){
  if(!uid||std::strlen(uid)!=16||!bytes||size<22||size>925||
      std::memcmp(bytes,"MHRM",4)||bytes[4]!=1||(bytes[5]!=2&&bytes[5]!=3)||std::memcmp(bytes+6,uid,16))return false;
  const int count=bytes[5];const bool overlap=count==3;
  const std::uint8_t* manifests[3]{};std::size_t lengths[3]{};std::size_t offset=22;
  storage::RecordType types[3]{};
  const std::uint8_t* payloads[3]{};std::size_t payload_sizes[3]{};
  for(int i=0;i<count;i++){
    types[i]=i==count-1?storage::RecordType::DeviceMaterial:storage::RecordType::KeySchedule;
    if(size-offset<4||bytes[offset]!=static_cast<std::uint8_t>(types[i])||bytes[offset+1])return false;
    const auto n=std::size_t(bytes[offset+2])|(std::size_t(bytes[offset+3])<<8);offset+=4;
    if(n>size-offset||!storage.can_install(types[i],bytes+offset,n,epoch,overlap&&i==0))return false;
    manifests[i]=bytes+offset;lengths[i]=n;offset+=n;
    std::uint8_t scope=0;std::uint32_t version=0;
    if(!ManifestInstallService::read_compact_manifest_metadata(manifests[i],n,scope,version,payloads[i],payload_sizes[i]))return false;
  }
  if(offset!=size)return false;
  const ProvisioningPayloadView schedule(payloads[count-2],payload_sizes[count-2]),device(payloads[count-1],payload_sizes[count-1]);
  if(schedule.key_schedule_id()!=device.key_schedule_id()||schedule.region_profile()!=device.region_profile()||
      schedule.radio_profile()!=device.radio_profile()||schedule.region_profile()!=0||schedule.radio_profile()!=0||
      epoch<schedule.schedule_valid_from()||epoch>schedule.schedule_valid_until())return false;
  if(overlap){
    const ProvisioningPayloadView previous(payloads[0],payload_sizes[0]);
    if(previous.key_schedule_id()>=schedule.key_schedule_id()||previous.region_profile()!=schedule.region_profile()||
        previous.radio_profile()!=schedule.radio_profile()||u32(manifests[0]+8)>=u32(manifests[1]+8)||
        epoch<previous.schedule_valid_from()||epoch>previous.schedule_valid_until()||
        epoch-schedule.schedule_valid_from()>=VerifiedIssuanceStorage::kScheduleOverlapSeconds)return false;
  }
  for(int i=0;i<count;i++){
    if(overlap&&i==0&&storage.status(types[i]).valid&&storage.status(types[i]).version>=u32(manifests[i]+8))continue;
    if(storage.install(types[i],manifests[i],lengths[i],epoch)!=ManifestInstallResult::Installed)return false;
  }
  ProvisioningActivationService activation(storage);
  return ProvisioningActivationService::succeeded(activation.activate_device_material(device,
      u32(manifests[count-1]+8),u32(manifests[count-1]+12),u32(manifests[count-1]+16)));
}
}
