#include "ihere/security/private_tag_protocol.hpp"
#include "../../../common/MioHereEmojiCatalog.h"
#include "ihere/security/sha256_hmac.hpp"
#include <ChaChaPoly.h>
#include <Crypto.h>
#include <cstring>

namespace ihere::security {
namespace {
constexpr std::size_t header=PrivateTagProtocol::kHeaderSize;
std::uint32_t u32(const std::uint8_t* p){return std::uint32_t(p[0])|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;}
void put32(std::uint8_t* p,std::uint32_t x){for(int i=0;i<4;i++)p[i]=std::uint8_t(x>>(8*i));}
bool equal(const std::uint8_t* a,const std::uint8_t* b,std::size_t n){std::uint8_t d=0;for(std::size_t i=0;i<n;i++)d|=a[i]^b[i];return d==0;}
bool parse_tags(const std::uint8_t* p,std::size_t size,std::size_t offset,
                std::array<PrivateTagName,4>& tags,std::size_t& count) {
  if(offset>=size || p[offset]>4)return false;count=p[offset++];
  for(std::size_t i=0;i<count;i++){
    if(offset>=size)return false;const auto n=p[offset++];
    if(n==0||n>16||offset+n>size)return false;
    std::memcpy(tags[i].text,p+offset,n);tags[i].text[n]=0;offset+=n;
    if(!PrivateTagProtocol::valid_tag(tags[i].text))return false;
    for(std::size_t j=0;j<i;j++)if(std::strcmp(tags[i].text,tags[j].text)==0)return false;
  }
  return offset==size;
}
std::size_t append_tags(std::uint8_t* out,std::size_t pos,
                       const std::array<PrivateTagName,4>& tags,std::size_t count){
  out[pos++]=count;
  for(std::size_t i=0;i<count;i++){const auto n=std::strlen(tags[i].text);out[pos++]=n;std::memcpy(out+pos,tags[i].text,n);pos+=n;}
  return pos;
}
void nonce(const std::uint8_t* wire,std::uint8_t out[12]){
  std::memcpy(out,wire+21,8);std::memcpy(out+8,wire+12,4);
}
bool cipher(bool encrypt,const std::uint8_t key[32],const std::uint8_t* h,
            const std::uint8_t* input,std::size_t size,std::uint8_t* out,
            std::uint8_t* auth) {
  std::uint8_t iv[12]{};nonce(h,iv);ChaChaPoly box;
  if(!box.setKey(key,32)||!box.setIV(iv,12))return false;
  box.addAuthData(h,header);
  if(encrypt){box.encrypt(out,input,size);box.computeTag(auth,16);return true;}
  box.decrypt(out,input,size);return box.checkTag(auth,16);
}
}
bool PrivateTagProtocol::valid_tag(const char* tag){
  if(!tag)return false;const auto n=std::strlen(tag);if(n==0||n>16)return false;
  bool dash=true;
  for(std::size_t i=0;i<n;i++){
    const char c=tag[i];if(c=='-'){if(dash)return false;dash=true;}
    else if((c>='a'&&c<='z')||(c>='0'&&c<='9'))dash=false;else return false;
  }
  return !dash;
}
void PrivateTagProtocol::clear(){clean(seed_.data(),seed_.size());schedule_id_=0;valid_=false;}
bool PrivateTagProtocol::set_material(const std::uint8_t* seed,std::uint32_t id){
  clear();if(!seed||id==0)return false;std::uint8_t nonzero=0;for(int i=0;i<32;i++)nonzero|=seed[i];
  if(!nonzero)return false;std::memcpy(seed_.data(),seed,32);schedule_id_=id;valid_=true;return true;
}
bool PrivateTagProtocol::derive(const char* domain,const std::uint8_t* data,std::size_t n,std::uint8_t out[32])const{
  if(!valid_||!domain||n>40)return false;
  std::uint8_t salt[4]{},info[96]{};put32(salt,schedule_id_);
  const auto len=std::strlen(domain);if(len+1+n>sizeof(info))return false;
  std::memcpy(info,domain,len);if(n)std::memcpy(info+len+1,data,n);
  return HkdfSha256::derive(salt,4,seed_.data(),32,info,len+1+n,out,32);
}
void PrivateTagProtocol::token(const std::uint8_t* h,std::uint8_t slot,const char* tag,std::uint8_t out[16])const{
  std::uint8_t key[32]{},input[47]{},digest[32]{};derive("MioHere/v2/tag-token",nullptr,0,key);
  std::memcpy(input,h,header);input[header]=slot;const auto n=std::strlen(tag);input[header+1]=n;
  std::memcpy(input+header+2,tag,n);HmacSha256::compute(key,32,input,header+2+n,digest);
  std::memcpy(out,digest,16);std::memset(key,0,32);
}
void PrivateTagProtocol::padding(const std::uint8_t* h,std::uint8_t slot,std::uint8_t out[16])const{
  std::uint8_t key[32]{},input[30]{},digest[32]{};derive("MioHere/v2/token-padding",nullptr,0,key);
  std::memcpy(input,h,header);input[header]=slot;HmacSha256::compute(key,32,input,sizeof(input),digest);
  std::memcpy(out,digest,16);std::memset(key,0,32);
}
std::size_t PrivateTagProtocol::match(const std::uint8_t* h,const std::uint8_t* tokens,
    const PrivateTagName* tags,std::size_t count,std::array<PrivateTagName,4>& found)const{
  std::size_t n=0;std::uint8_t expected[16]{};
  for(std::size_t i=0;i<count&&n<4;i++){
    if(!valid_tag(tags[i].text))continue;
    for(std::uint8_t slot=0;slot<4;slot++){
      token(h,slot,tags[i].text,expected);
      if(equal(expected,tokens+16*slot,16)){
        bool duplicate=false;for(std::size_t j=0;j<n;j++)duplicate|=std::strcmp(found[j].text,tags[i].text)==0;
        if(!duplicate)found[n++]=tags[i];break;
      }
    }
  }
  return n;
}
bool PrivateTagProtocol::encode(const std::uint8_t* p,std::size_t size,const char* tag,
    std::uint32_t now,const std::uint8_t prefix[8],std::uint8_t* out,std::size_t cap,std::size_t& written)const{
  written=0;if(!valid_||!p||!prefix||!out||size<17||size>160||p[0]!='I'||p[1]!='H'||p[2]!=1||!now)return false;
  const auto kind=p[3];if(kind!=1&&kind!=2&&kind!=5&&kind!=6)return false;
  if(cap<kMaxWireSize)return false;
  std::memcpy(out,p,16);out[2]=2;out[16]=std::uint8_t(schedule_id_);
  put32(out+17,now);std::memcpy(out+21,prefix,8);
  std::uint8_t key[32]{},auth[32]{},digest[32]{};
  std::array<PrivateTagName,4> tags{};std::size_t count=0;
  if(kind==1){
    if(!parse_tags(p,size,16,tags,count))return false;
    for(std::uint8_t i=0;i<4;i++){if(i<count)token(out,i,tags[i].text,out+header+16*i);else padding(out,i,out+header+16*i);}
    derive("MioHere/v2/discovery-auth",nullptr,0,key);
    HmacSha256::compute(key,32,out,header+64,auth);std::memcpy(out+header+64,auth,16);written=header+80;
  }else if(kind==6){
    if(size<51 || (unsigned(p[48])|(unsigned(p[49])<<8))>=MIOHERE_NODE_AVATAR_COUNT || !parse_tags(p,size,50,tags,count))return false;
    Sha256::digest(p+16,32,digest);
    if(!equal(digest,p+4,8))return false;
    std::uint8_t body[98]{};std::memcpy(body,p+16,34);
    for(std::uint8_t i=0;i<4;i++){if(i<count)token(out,i,tags[i].text,body+34+16*i);else padding(out,i,body+34+16*i);}
    derive("MioHere/v2/node-identity",p+4,8,key);
    if(!cipher(true,key,out,body,sizeof(body),out+header,out+header+sizeof(body)))return false;
    written=header+sizeof(body)+16;std::memset(body,0,sizeof(body));
  }else if(kind==2){
    if(!valid_tag(tag)||size<18||p[16]>24||p[17]==0||p[17]>120||size!=18u+p[16]+p[17])return false;
    std::uint8_t scope[25]{};std::memcpy(scope,p+4,8);const auto len=std::strlen(tag);
    scope[8]=len;std::memcpy(scope+9,tag,len);derive("MioHere/v2/channel-chat",scope,9+len,key);
    if(!cipher(true,key,out,p+18+p[16],p[17],out+header,out+header+p[17]))return false;
    written=header+p[17]+16;
  }else{
    std::uint8_t body[70]{};
    if(p[16]==0){if(size!=17)return false;}
    else if(p[16]==1){
      if(size<24||p[17]>3||!parse_tags(p,size,22,tags,count)||count==0)return false;
      body[0]=1;std::memcpy(body+1,p+17,5);
    }else return false;
    for(std::uint8_t i=0;i<4;i++){if(i<count)token(out,i,tags[i].text,body+6+16*i);else padding(out,i,body+6+16*i);}
    derive("MioHere/v2/channel-heat",p+4,8,key);
    if(!cipher(true,key,out,body,sizeof(body),out+header,out+header+sizeof(body)))return false;
    written=header+sizeof(body)+16;std::memset(body,0,sizeof(body));
  }
  std::memset(key,0,32);std::memset(auth,0,32);return true;
}
bool PrivateTagProtocol::decode(const std::uint8_t* wire,std::size_t size,const PrivateTagName* listening,
    std::size_t count,std::uint32_t now,PrivateTagDecoded& out)const{
  out=PrivateTagDecoded{};
  if(!valid_||!wire||!listening||count>40||size<header+16||size>kMaxWireSize||wire[0]!='I'||wire[1]!='H'||wire[2]!=2||wire[16]!=std::uint8_t(schedule_id_))return false;
  const auto sent=u32(wire+17);const auto delta=std::int64_t(sent)-std::int64_t(now);
  if(delta < -120 || delta > 120)return false;
  const auto kind=wire[3];std::uint8_t key[32]{},digest[32]{};
  std::array<PrivateTagName,4> tags{};std::size_t matched=0;
  auto* p=out.local_payload.data();std::memcpy(p,wire,16);p[2]=1;
  if(kind==1){
    if(size!=header+80)return false;derive("MioHere/v2/discovery-auth",nullptr,0,key);
    HmacSha256::compute(key,32,wire,header+64,digest);
    if(!equal(digest,wire+header+64,16))return false;
    matched=match(wire,wire+header,listening,count,tags);out.size=append_tags(p,16,tags,matched);
  }else if(kind==6){
    if(size!=header+98+16)return false;
    std::uint8_t body[98]{},auth[16]{};
    derive("MioHere/v2/node-identity",wire+4,8,key);std::memcpy(auth,wire+size-16,16);
    if(!cipher(false,key,wire,wire+header,sizeof(body),body,auth))return false;
    Sha256::digest(body,32,digest);if(!equal(digest,wire+4,8))return false;
    if((unsigned(body[32])|(unsigned(body[33])<<8))>=MIOHERE_NODE_AVATAR_COUNT)return false;
    matched=match(wire,body+34,listening,count,tags);
    if(!matched)return false;
    std::memcpy(p+16,body,34);out.size=append_tags(p,50,tags,matched);
    std::memset(body,0,sizeof(body));
  }else if(kind==2){
    const auto length=size-header-16;if(length==0||length>120)return false;
    std::uint8_t plain[120]{},auth[16]{},scope[25]{};bool found=false;
    for(std::size_t i=0;i<count;i++){
      if(!valid_tag(listening[i].text))continue;
      std::memcpy(scope,wire+4,8);const auto n=std::strlen(listening[i].text);scope[8]=n;
      std::memcpy(scope+9,listening[i].text,n);derive("MioHere/v2/channel-chat",scope,9+n,key);
      std::memcpy(auth,wire+size-16,16);
      if(cipher(false,key,wire,wire+header,length,plain,auth)){out.channel=listening[i];found=true;break;}
    }
    if(!found){std::memset(plain,0,sizeof(plain));return false;}
    static const char digits[]="0123456789abcdef";
    p[16]=21;p[17]=length;std::memcpy(p+18,"Node ",5);
    for(int i=0;i<8;i++){p[23+2*i]=digits[wire[4+i]>>4];p[24+2*i]=digits[wire[4+i]&15];}
    std::memcpy(p+39,plain,length);out.size=39+length;std::memset(plain,0,sizeof(plain));
  }else if(kind==5){
    if(size!=header+70+16)return false;std::uint8_t body[70]{},auth[16]{};
    derive("MioHere/v2/channel-heat",wire+4,8,key);std::memcpy(auth,wire+size-16,16);
    if(!cipher(false,key,wire,wire+header,sizeof(body),body,auth)){std::memset(body,0,sizeof(body));return false;}
    if(body[0]>1 || body[1]>3)return false;
    matched=match(wire,body+6,listening,count,tags);
    if(!body[0]||matched==0){p[16]=0;out.size=17;}
    else {p[16]=1;std::memcpy(p+17,body+1,5);out.size=append_tags(p,22,tags,matched);}
    std::memset(body,0,sizeof(body));
  }else return false;
  // Both generation copies of one logical packet share an identity, while
  // their ciphertext/authentication differ. Only authenticated packets reach
  // this point; exclude the generation hint from the identity hash.
  std::uint8_t identity[28]{};std::memcpy(identity,wire,16);std::memcpy(identity+16,wire+17,12);
  Sha256::digest(identity,sizeof(identity),digest);std::memcpy(out.packet_id.data(),digest,16);out.sent_at=sent;
  std::memset(key,0,32);return true;
}
}
