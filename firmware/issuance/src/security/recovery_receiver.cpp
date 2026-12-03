#include "ihere/security/recovery_receiver.hpp"
#include "ihere/security/sha256_hmac.hpp"
#include <ChaChaPoly.h>
#include <cstring>
extern "C" {
#include "ihere/security/tweetnacl/tweetnacl.h"
}
namespace ihere::security {
namespace {
void wipe(void* p,std::size_t n){auto v=static_cast<volatile std::uint8_t*>(p);while(n--)*v++=0;}
bool nonzero(const std::uint8_t* p,std::size_t n){std::uint8_t a=0;while(n--)a|=*p++;return a!=0;}
bool valid_uid(const char* uid){
  if(!uid||std::strlen(uid)!=16)return false;
  for(int i=0;i<16;i++)if(!((uid[i]>='0'&&uid[i]<='9')||(uid[i]>='A'&&uid[i]<='F')))return false;
  return true;
}
}
void RecoveryReceiver::clear(){wipe(secret_.data(),secret_.size());wipe(request_.data(),request_.size());active_=false;started_=0;}
bool RecoveryReceiver::begin(const char* uid,const std::uint8_t* entropy,std::uint32_t now,std::uint8_t* request){
  clear();if(!valid_uid(uid)||!entropy||!request||!nonzero(entropy,32)||!nonzero(entropy+32,16))return false;
  std::memcpy(secret_.data(),entropy,32);
  std::memcpy(request_.data(),"MHRQ",4);request_[4]=1;
  std::memcpy(request_.data()+5,uid,16);std::memcpy(request_.data()+21,entropy+32,16);
  crypto_scalarmult_base(request_.data()+37,secret_.data());
  std::memcpy(request,request_.data(),kRequestSize);started_=now;active_=true;return true;
}
bool RecoveryReceiver::open(const std::uint8_t* sealed,std::size_t size,std::uint32_t now,
    std::uint8_t* plain,std::size_t capacity,std::size_t& written){
  written=0;if(!active_)return false;
  // Every commit attempt consumes the request, including malformed requests.
  active_=false;
  if(std::uint32_t(now-started_)>=kLifetimeMs||!sealed||!plain||size<100||size>kMaximumBundle||
      std::memcmp(sealed,"MHRB",4)||sealed[4]!=1||
      std::memcmp(sealed+5,request_.data()+5,32)) {clear();return false;}
  const std::size_t length=sealed[81]|(std::size_t(sealed[82])<<8);
  if(length==0||length>capacity||size!=83+length+16){clear();return false;}
  std::uint8_t shared[32]{},key[32]{};
  crypto_scalarmult(shared,secret_.data(),sealed+37);
  if(!nonzero(shared,32)){wipe(shared,32);clear();return false;}
  constexpr char domain[]="MioHere/device-restoration/v1";
  std::uint8_t info[sizeof(domain)-1+16+32+32]{};
  std::memcpy(info,domain,sizeof(domain)-1);
  auto pos=sizeof(domain)-1;
  std::memcpy(info+pos,request_.data()+5,16);pos+=16;
  std::memcpy(info+pos,request_.data()+37,32);pos+=32;
  std::memcpy(info+pos,sealed+37,32);
  const bool derived=HkdfSha256::derive(request_.data()+21,16,shared,32,info,sizeof(info),key,32);
  bool ok=false;
  if(derived){
    ChaChaPoly box;
    if(box.setKey(key,32)&&box.setIV(sealed+69,12)){
      box.addAuthData(sealed,83);box.decrypt(plain,sealed+83,length);
      ok=box.checkTag(sealed+83+length,16);
    }
  }
  wipe(shared,32);wipe(key,32);wipe(info,sizeof(info));clear();
  if(!ok){wipe(plain,length);return false;}
  written=length;return true;
}
}
