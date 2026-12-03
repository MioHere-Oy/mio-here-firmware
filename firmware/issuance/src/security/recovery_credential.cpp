#include "ihere/security/recovery_credential.hpp"
#include "ihere/security/sha256_hmac.hpp"
#include "ihere/security/device_identity.hpp"
#include <cstring>

namespace ihere::security {
namespace {
bool uid_valid(const char* uid){
  if(!uid||std::strlen(uid)!=16)return false;
  for(int i=0;i<16;i++)if(!((uid[i]>='0'&&uid[i]<='9')||(uid[i]>='A'&&uid[i]<='F')))return false;
  return true;
}
bool nonzero(const std::uint8_t* p,std::size_t n){std::uint8_t x=0;for(std::size_t i=0;i<n;i++)x|=p[i];return x!=0;}
void mac(const std::uint8_t* seed,const char* uid,const std::uint8_t* input,std::size_t n,std::uint8_t out[32]){
  const char domain[]="MioHere/recovery-credential/v1";std::uint8_t key[32]{};
  HkdfSha256::derive(reinterpret_cast<const std::uint8_t*>(uid),16,seed,32,
      reinterpret_cast<const std::uint8_t*>(domain),sizeof(domain)-1,key,32);
  HmacSha256::compute(key,32,input,n,out);std::memset(key,0,sizeof(key));
}
}
bool RecoveryCredentialProof::create(const std::uint8_t* seed,const char* uid,const char* device,
    std::uint32_t version,const std::uint8_t* public_key,const std::uint8_t* id,
    std::uint8_t* out,std::size_t cap,std::size_t& written){
  written=0;if(!seed||!uid_valid(uid)||!device||!public_key||!id||!out||!version)return false;
  const auto n=std::strlen(device);if(n==0||n>63||cap<106+n||!nonzero(seed,32)||!nonzero(public_key,32)||!nonzero(id,16))return false;
  if(!valid_miohere_device_id(reinterpret_cast<const std::uint8_t*>(device),n))return false;
  for(std::size_t i=0;i<n;i++)if(device[i]<32||device[i]>126)return false;
  std::memcpy(out,"MHRC",4);out[4]=1;std::memcpy(out+5,uid,16);
  std::memcpy(out+21,public_key,32);std::memcpy(out+53,id,16);
  for(int i=0;i<4;i++)out[69+i]=std::uint8_t(version>>(8*i));
  out[73]=n;std::memcpy(out+74,device,n);mac(seed,uid,out,74+n,out+74+n);
  written=106+n;return true;
}
bool RecoveryCredentialProof::verify(const std::uint8_t* seed,const char* uid,
    const std::uint8_t* p,std::size_t size){
  if(!seed||!uid_valid(uid)||!p||size<107||size>kMaximumSize||std::memcmp(p,"MHRC",4)||
      p[4]!=1||std::memcmp(p+5,uid,16)||p[73]==0||p[73]>63||size!=106u+p[73]||!valid_miohere_device_id(p+74,p[73]))return false;
  std::uint8_t expected[32]{};mac(seed,uid,p,size-32,expected);
  std::uint8_t difference=0;for(std::size_t i=0;i<32;i++)difference|=expected[i]^p[size-32+i];
  std::memset(expected,0,32);return difference==0;
}
}
