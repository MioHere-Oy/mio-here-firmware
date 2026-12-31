#include <Arduino.h>
#include <nrf.h>
#include <nrf_soc.h>
#include <cstring>
#include <algorithm>
#include "MioHereFactoryTrust.h"
#include "MioHereIssuance.h"
#include "MioHereIssuanceFlash.h"
#include "MioHereMaintenanceFramer.h"
#ifdef MIOHERE_FACTORY_RECEIPT_V1
#include "MioHereInstallDigest.h"
#endif
#include "MioHerePrivateTag.h"
#include "ihere/security/issuance_state.hpp"
#include "ihere/security/provisioning_activation_service.hpp"
#include "ihere/security/provisioning_payload.hpp"
#include "ihere/security/runtime_auth_store.hpp"
#include "ihere/security/sha256_hmac.hpp"
#include "ihere/security/recovery_credential.hpp"
#include "ihere/security/recovery_receiver.hpp"
#include "ihere/security/recovery_bundle.hpp"

#if defined(MIOHERE_T9_KEYBOARD)
extern "C" uint32_t miohere_keyboard_phone_utc();
#endif

namespace {
using namespace ihere;
using storage::RecordType;
using security::IssuanceState;
static uint32_t u32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
}
static void put32(uint8_t* p,uint32_t x) { for(int i=0;i<4;i++) p[i]=uint8_t(x>>(8*i)); }
static void hex(char* out,const uint8_t* data,size_t n) {
  const char* digits="0123456789abcdef";
  for(size_t i=0;i<n;i++){out[2*i]=digits[data[i]>>4];out[2*i+1]=digits[data[i]&15];}out[2*n]=0;
}
const char* uid() {
  static char value[17]{};
  if (!value[0]) snprintf(value,sizeof(value),"%08lX%08lX",
      (unsigned long)NRF_FICR->DEVICEID[1],(unsigned long)NRF_FICR->DEVICEID[0]);
  return value;
}
struct Context {
  MioHereIssuanceFlash flash;
  storage::FlashKeyStorage backing;
  security::Ed25519VerificationWorkspace workspace;
  security::VerifiedIssuanceStorage material;
  security::ProvisioningActivationService activation;
  security::PrivateTagProtocol privacy;
  security::PrivateTagProtocol previous_privacy;
  uint32_t previous_until{0};
  security::RecoveryReceiver recovery;
  std::array<uint8_t,1024> recovery_upload{},recovery_plain{};
  std::array<uint8_t,32> recovery_digest{};
  size_t recovery_size{0},recovery_received{0};
  bool recovery_requested{false};
  uint32_t privacy_version{0};
  bool time_known{false};
  uint32_t epoch{0}, time_at{0};
  Context():backing(flash),material(backing,kMioHereFactoryManifestPublicKey,uid(),workspace),activation(material) {}
  uint32_t now() const {
#if defined(MIOHERE_T9_KEYBOARD)
    // USB maintenance may initialize issuance before the owner phone connects.
    // It must never take precedence over the keyboard's paired phone clock.
    if (const auto utc = miohere_keyboard_phone_utc()) return utc;
#endif
    return epoch + uint32_t(millis()-time_at)/1000;
  }
  IssuanceState state() const { return security::evaluate_issuance(material,time_known,now()); }
  security::PrivateTagProtocol* private_protocol() {
    if(state()!=IssuanceState::Ready){privacy.clear();previous_privacy.clear();previous_until=0;privacy_version=0;return nullptr;}
    const auto version=material.status(RecordType::KeySchedule).version;
    if(privacy_version!=version){
      uint8_t bytes[72]{};size_t size=0;
      if(!material.read(RecordType::KeySchedule,bytes,sizeof(bytes),size))return nullptr;
      const security::ProvisioningPayloadView view(bytes,size);
      const bool ok=privacy.set_material(view.schedule_seed(),view.key_schedule_id());
      memset(bytes,0,sizeof(bytes));if(!ok)return nullptr;privacy_version=version;
      previous_privacy.clear();previous_until=0;
      if(material.previous_schedule(now(),bytes)){
        const security::ProvisioningPayloadView previous(bytes,72);
        if(previous_privacy.set_material(previous.schedule_seed(),previous.key_schedule_id())){
          uint8_t current[72]{};size_t length=0;
          if(material.read(RecordType::KeySchedule,current,sizeof(current),length)){
            const security::ProvisioningPayloadView active(current,length);
            previous_until=std::min(previous.schedule_valid_until(),
                active.schedule_valid_from()+security::VerifiedIssuanceStorage::kScheduleOverlapSeconds-1);
          }
          memset(current,0,sizeof(current));
        }
        memset(bytes,0,sizeof(bytes));
      }
    }
    if(previous_until&&now()>previous_until){previous_privacy.clear();previous_until=0;}
    return &privacy;
  }
};
Context& context(){static Context value;return value;}
MioHereMaintenanceFramer framer;
uint32_t last_byte=0;

void device_id(char out[64]) {
  uint8_t bytes[128]{};size_t size=0;out[0]=0;
  if(context().material.read(RecordType::DeviceMaterial,bytes,sizeof(bytes),size) && size==128) {
    const size_t n=size_t(bytes[26]) | size_t(bytes[27])<<8;
    if(n>0 && n<64 && 64+n<=size) {
      for(size_t i=0;i<n;i++) if(bytes[64+i]<32 || bytes[64+i]>126) return;
      memcpy(out,bytes+64,n);out[n]=0;
    }
  }
  memset(bytes,0,sizeof(bytes));
}
void print_string(const char* text) {
  Serial.print('"');
  for(const char* p=text;*p;p++){if(*p=='"'||*p=='\\')Serial.print('\\');Serial.print(*p);}
  Serial.print('"');
}
const char* auth_text() {
  switch(context().state()) {
    case IssuanceState::Ready:return "AUTH_OK";
    case IssuanceState::PhoneTimeRequired:return "NEEDS_TIME";
    case IssuanceState::Expired:return "LIMITED";
    default:return "NO_KEY";
  }
}
uint32_t schedule_summary(char fingerprint[17]) {
  uint8_t bytes[72]{},digest[32]{};size_t size=0;fingerprint[0]=0;
  if(!context().material.read(RecordType::KeySchedule,bytes,sizeof(bytes),size) || size!=72) return 0;
  security::ProvisioningPayloadView view(bytes,size);
  const uint32_t id=view.key_schedule_id();
  security::Sha256::digest(view.schedule_seed(),32,digest);hex(fingerprint,digest,8);
  memset(bytes,0,sizeof(bytes));memset(digest,0,sizeof(digest));return id;
}
void identify(const char* tag) {
  char did[64]{},fingerprint[17]{};device_id(did);const auto sid=schedule_summary(fingerprint);
  auto& c=context();
  Serial.printf("[MioHere] %s={\"company\":\"MioHere Oy\",\"product\":\"MioHere\",\"mcu\":\"nRF52840\",\"firmware_version\":\"%s\",\"hardware_uid\":\"%s\",\"auth_state\":\"%s\",\"clock_ready\":%s,\"current_device_id\":",
      tag,FIRMWARE_VERSION,uid(),auth_text(),c.time_known?"true":"false");
  if(did[0]) print_string(did);else Serial.print("null");
  Serial.printf(",\"key_schedule_ready\":%s,\"key_schedule_id\":",sid?"true":"false");
  if(sid) Serial.print(sid);else Serial.print("null");
  Serial.print(",\"key_schedule_record_version\":");
  if(sid)Serial.print(c.material.status(RecordType::KeySchedule).version);else Serial.print("null");
  Serial.print(",\"key_schedule_fingerprint\":");
  if(sid)print_string(fingerprint);else Serial.print("null");
#ifdef MIOHERE_FACTORY_RECEIPT_V1
#if defined(MIOHERE_T9_KEYBOARD)
  Serial.print(",\"board\":\"miohere_t9\",\"variant\":\"keyboard\",\"receipt_schema\":1");
#elif defined(MIOHERE_FACTORY_T9)
  Serial.print(",\"board\":\"miohere_t9\",\"variant\":\"standard\",\"receipt_schema\":1");
#else
  Serial.print(",\"board\":\"miohere_card\",\"receipt_schema\":1");
#endif
#endif
  Serial.println("}");
}
#ifdef MIOHERE_FACTORY_RECEIPT_V1
void receipt(bool ok,uint8_t type,uint32_t version,const char* error,const InstallDigest* result=nullptr) {
#else
void receipt(bool ok,uint8_t type,uint32_t version,const char* error) {
#endif
  char did[64]{};device_id(did);
  Serial.printf("[MioHere] maintenance.receipt.json={\"result\":\"%s\",\"hardware_uid\":\"%s\",\"device_id\":",ok?"SUCCESS":"FAILED",uid());
  if(did[0])print_string(did);else Serial.print("null");
  Serial.printf(",\"auth_state\":\"%s\",\"record_type\":%u,\"manifest_version\":%lu,\"record_version\":%lu",
      auth_text(),unsigned(type),(unsigned long)version,(unsigned long)version);
#ifdef MIOHERE_FACTORY_RECEIPT_V1
  if(ok && result) {
    char mh[65]{},ph[65]{};
    hex(mh,result->manifest,32);
    hex(ph,result->payload,32);
    Serial.printf(",\"manifest_hash\":\"%s\",\"payload_hash\":\"%s\"",mh,ph);
  }
#endif
  if(error){Serial.print(",\"error\":");print_string(error);}Serial.println("}");
}
void install(const uint8_t* p,size_t size) {
  if(size<2+118 || p[0]>1 || p[1]!=0){receipt(false,255,0,"MALFORMED");return;}
  auto& c=context();const auto type=static_cast<RecordType>(p[0]);
  const auto* m=p+2;const size_t n=size-2;const uint32_t version=u32(m+8);
  if(!c.time_known){receipt(false,p[0],version,"TIME_REQUIRED");return;}
  const auto result=c.material.install(type,m,n,c.now());
  if(result!=security::ManifestInstallResult::Installed){receipt(false,p[0],version,"VERIFY_OR_COMMIT_FAILED");return;}
  uint8_t bytes[128]{};size_t length=0;
  if(!c.material.read(type,bytes,sizeof(bytes),length)){receipt(false,p[0],version,"READBACK_FAILED");return;}
  const security::ProvisioningPayloadView view(bytes,length);
  const auto active=type==RecordType::DeviceMaterial
      ? c.activation.activate_device_material(view,version,u32(m+12),u32(m+16))
      : c.activation.activate_key_schedule(view,version);
  memset(bytes,0,sizeof(bytes));
  const bool ok=security::ProvisioningActivationService::succeeded(active) &&
      (type==RecordType::KeySchedule || c.state()==IssuanceState::Ready);
#ifdef MIOHERE_FACTORY_RECEIPT_V1
  InstallDigest resultDigest;
  if(ok && !resultDigest.verify(c.backing,type,m,n)){
    receipt(false,p[0],version,"STORAGE_MISMATCH");
    return;
  }
  receipt(ok,p[0],version,ok?nullptr:"ACTIVATION_FAILED",&resultDigest);
#else
  receipt(ok,p[0],version,ok?nullptr:"ACTIVATION_FAILED");
#endif
}
void command(uint8_t cmd,const uint8_t* payload,size_t size) {
  switch(cmd) {
    case 1:if(size==0)Serial.println("[MioHere] maintenance.pong");break;
    case 2:if(size==0)identify("maintenance.status.json");break;
    case 3:install(payload,size);break;
    case 4:if(size==0)identify("maintenance.identify.json");break;
    case 5:if(size==0){Serial.println("[MioHere] maintenance.reboot.begin");Serial.flush();delay(30);NVIC_SystemReset();}break;
    case 6:if(size==0){Serial.println("[MioHere] maintenance.enter_dfu.mode=UF2");Serial.flush();delay(30);sd_power_gpregret_clr(0,0xff);sd_power_gpregret_set(0,0x57);NVIC_SystemReset();}break;
    case 7:if(size==4){miohere_issuance_set_time(u32(payload));Serial.println("[MioHere] maintenance.time.ready");}break;
    default:Serial.println("[MioHere] maintenance.unsupported");break;
  }
}
}
extern "C" void miohere_issuance_begin(){(void)context();}
extern "C" void miohere_issuance_set_time(uint32_t seconds){auto& c=context();c.epoch=seconds;c.time_at=millis();c.time_known=true;}
extern "C" bool miohere_issuance_ready(){
#if defined(MIOHERE_T9_KEYBOARD)
  if (!miohere_keyboard_phone_utc()) return false;
#endif
  return context().state()==IssuanceState::Ready;
}
extern "C" bool miohere_issuance_requires_recovery(){return security::needs_issuance_recovery(context().state());}
extern "C" bool miohere_issuance_usb_byte(uint8_t byte){
  if(framer.collecting() && uint32_t(millis()-last_byte)>1500)framer.reset();
  if(!framer.collecting() && byte!=0x43)return false;
  last_byte=millis();
  if(framer.feed(byte)){command(framer.command(),framer.payload(),framer.length());framer.reset();}
  return true;
}
extern "C" size_t miohere_issuance_status(uint8_t* out,size_t capacity){
  if(!out || capacity<102)return 0;
  memset(out,0,102);auto& c=context();out[0]=static_cast<uint8_t>(c.state());out[1]=c.time_known;
#if defined(MIOHERE_T9_KEYBOARD)
  if (!miohere_keyboard_phone_utc()) {
    out[1]=0;
    if (c.state()!=IssuanceState::RecoveryRequired)
      out[0]=static_cast<uint8_t>(IssuanceState::PhoneTimeRequired);
  }
#endif
  memcpy(out+2,uid(),16);char did[64]{},fingerprint[17]{};device_id(did);
  out[18]=strlen(did);memcpy(out+19,did,out[18]);
  put32(out+82,schedule_summary(fingerprint));put32(out+86,c.material.status(RecordType::DeviceMaterial).version);
  put32(out+90,c.material.status(RecordType::KeySchedule).version);
  if(fingerprint[0])for(int i=0;i<8;i++){char pair[3]={fingerprint[2*i],fingerprint[2*i+1],0};out[94+i]=strtoul(pair,nullptr,16);}
  return 102;
}
extern "C" void miohere_private_transport_key(uint8_t out[16]){
  static const char domain[]="MioHere/v2/transport";uint8_t digest[32]{};
  security::Sha256::digest(reinterpret_cast<const uint8_t*>(domain),sizeof(domain)-1,digest);
  memcpy(out,digest,16);
}
extern "C" bool miohere_private_encode(const uint8_t* local,size_t size,const char* tag,
    const uint8_t sender[8],uint8_t* wire,size_t capacity,size_t* written,
    uint8_t* previous,size_t* previous_written){
  if(written)*written=0;
  if(previous_written)*previous_written=0;
  if(!local||size<16||!sender||!written||!previous||!previous_written||memcmp(local+4,sender,8)!=0)return false;
  auto& c=context();auto* protocol=c.private_protocol();if(!protocol)return false;
  uint8_t random[8]{};bool have=false;
  for(int i=0;i<100;i++){
    const auto result=sd_rand_application_vector_get(random,sizeof(random));
    if(result==NRF_SUCCESS){have=true;break;}
    if(result!=NRF_ERROR_SOC_RAND_NOT_ENOUGH_VALUES)break;delay(1);
  }
  if(!have)return false;
  const auto now=c.now();
  if(!protocol->encode(local,size,tag,now,random,wire,capacity,*written))return false;
  if(c.previous_until&&!c.previous_privacy.encode(local,size,tag,now,random,previous,capacity,*previous_written))return false;
  return true;
}
extern "C" bool miohere_private_decode(const uint8_t* wire,size_t size,
    const security::PrivateTagName* tags,size_t count,security::PrivateTagDecoded* out){
  auto& c=context();auto* protocol=c.private_protocol();
  if(!protocol||!out)return false;
  return protocol->decode(wire,size,tags,count,c.now(),*out)||
      (c.previous_until&&c.previous_privacy.decode(wire,size,tags,count,c.now(),*out));
}
extern "C" size_t miohere_recovery_enroll(const uint8_t public_key[32],const uint8_t id[16],uint8_t* out,size_t capacity){
  auto& c=context();if(c.state()!=IssuanceState::Ready)return 0;
  uint8_t material[128]{};size_t size=0;char did[64]{};device_id(did);
  if(!c.material.read(RecordType::DeviceMaterial,material,sizeof(material),size))return 0;
  const security::ProvisioningPayloadView view(material,size);size_t written=0;
  const bool ok=security::RecoveryCredentialProof::create(view.device_seed(),uid(),did,
      c.material.status(RecordType::DeviceMaterial).version,public_key,id,out,capacity,written);
  memset(material,0,sizeof(material));return ok?written:0;
}
extern "C" void miohere_recovery_cancel(){
  auto& c=context();c.recovery.clear();c.recovery_requested=false;
  c.recovery_size=c.recovery_received=0;
  memset(c.recovery_upload.data(),0,c.recovery_upload.size());
  memset(c.recovery_plain.data(),0,c.recovery_plain.size());
  memset(c.recovery_digest.data(),0,c.recovery_digest.size());
}
extern "C" size_t miohere_recovery_request(uint8_t* out,size_t capacity){
  miohere_recovery_cancel();if(!out||capacity<security::RecoveryReceiver::kRequestSize)return 0;
  uint8_t entropy[48]{};size_t position=0;
  // The SoftDevice pool may contain fewer than 48 bytes. Consume bounded
  // pieces; never replace missing random bytes with a software PRNG.
  for(int attempt=0;attempt<200&&position<sizeof(entropy);attempt++){
    const auto n=std::min(size_t(8),sizeof(entropy)-position);
    const auto result=sd_rand_application_vector_get(entropy+position,n);
    if(result==NRF_SUCCESS)position+=n;
    else if(result!=NRF_ERROR_SOC_RAND_NOT_ENOUGH_VALUES)break;
    else delay(1);
  }
  auto& c=context();const bool ok=position==sizeof(entropy)&&c.recovery.begin(uid(),entropy,millis(),out);
  memset(entropy,0,sizeof(entropy));c.recovery_requested=ok;
  return ok?security::RecoveryReceiver::kRequestSize:0;
}
extern "C" bool miohere_recovery_upload_begin(size_t size,const uint8_t digest[32]){
  auto& c=context();if(!c.recovery_requested||!digest||size<100||size>c.recovery_upload.size())return false;
  c.recovery_size=size;c.recovery_received=0;memcpy(c.recovery_digest.data(),digest,32);return true;
}
extern "C" bool miohere_recovery_upload_chunk(size_t offset,const uint8_t* bytes,size_t size){
  auto& c=context();
  if(!c.recovery_requested||!bytes||size==0||size>180||!c.recovery_size||offset!=c.recovery_received||
      size>c.recovery_size-c.recovery_received)return false;
  memcpy(c.recovery_upload.data()+offset,bytes,size);c.recovery_received+=size;return true;
}
extern "C" bool miohere_recovery_commit(){
  auto& c=context();bool ok=false;uint8_t digest[32]{};size_t written=0;
  if(c.time_known&&c.recovery_requested&&c.recovery_size&&c.recovery_received==c.recovery_size){
    security::Sha256::digest(c.recovery_upload.data(),c.recovery_size,digest);
    uint8_t difference=0;for(int i=0;i<32;i++)difference|=digest[i]^c.recovery_digest[i];
    if(!difference&&c.recovery.open(c.recovery_upload.data(),c.recovery_size,millis(),
        c.recovery_plain.data(),c.recovery_plain.size(),written)){
      ok=security::install_recovery_bundle(c.material,uid(),c.recovery_plain.data(),written,c.now())&&
          c.state()==IssuanceState::Ready;
      c.privacy.clear();c.privacy_version=0;
    }
  }
  memset(digest,0,sizeof(digest));miohere_recovery_cancel();return ok;
}
