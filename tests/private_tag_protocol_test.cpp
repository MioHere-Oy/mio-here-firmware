#include "ihere/security/private_tag_protocol.hpp"
#include "ihere/security/recovery_credential.hpp"
#include "ihere/security/sha256_hmac.hpp"
#include "MioHereTagChannel.h"
#include "../firmware/handheld/Discovery.h"
#include <array>
#include <cassert>
#include <cstring>
#include <cstdio>

namespace {
bool contains(const std::uint8_t* bytes,std::size_t n,const char* text){
  const auto m=std::strlen(text);
  for(std::size_t i=0;i+m<=n;i++)if(std::memcmp(bytes+i,text,m)==0)return true;
  return false;
}
void header(std::uint8_t* p,std::uint8_t kind,std::uint8_t seq){
  p[0]='I';p[1]='H';p[2]=1;p[3]=kind;
  for(int i=0;i<8;i++)p[4+i]=i+1;p[12]=seq;
}
}
void test_private_tag_protocol(){
  using namespace ihere::security;
  PrivateTagProtocol tx,rx,wrong;
  std::uint8_t seed[32]{},bad[32]{};std::memset(seed,0x22,32);std::memset(bad,0x44,32);
  assert(tx.set_material(seed,7)&&rx.set_material(seed,7)&&wrong.set_material(bad,7));
  const std::uint8_t prefix[8]={11,12,13,14,15,16,17,18};
  constexpr std::uint32_t now=1800000000;
  std::array<std::uint8_t,165> wire{};std::size_t size=0;
  // Exercise the production channel-name bridge, not only bare codec tags.
  const auto hiking=miohere::localTag("#miohere-tag-hiking");
  const auto cycling=miohere::localTag("#miohere-tag-cycling");
  assert(hiking && std::strcmp(hiking,"hiking")==0);
  assert(cycling && std::strcmp(cycling,"cycling")==0);
  assert(!miohere::localTag(nullptr));
  assert(!miohere::localTag("#miohere-discovery"));
  assert(!miohere::localTag("#miohere-tags-hiking"));
  assert(!miohere::localTag("#miohere-tag-"));
  assert(!miohere::localTag("#miohere-tag--hiking"));
  assert(!miohere::localTag("#miohere-tag-abcdefghijklmnopq"));
  assert(std::strcmp(miohere::localTag("#miohere-tag-abcdefghijklmnop"),"abcdefghijklmnop")==0);
  PrivateTagName listening[2]{};std::strcpy(listening[0].text,hiking);std::strcpy(listening[1].text,cycling);
  PrivateTagDecoded out;
  {
    handheld::Preferences choices;
    for (const char* name : {"hiking", "cycling", "music", "winter-sports"})
      assert(choices.toggleShare(name));
    handheld::Selection selected;
    selected.collect(choices, [](const char*) { return true; });
    std::uint8_t frame[119]{};
    header(frame, 1, 51);
    std::memcpy(frame+16, selected.bytes, selected.size);
    assert(tx.encode(frame,16+selected.size,nullptr,now,prefix,wire.data(),wire.size(),size));
    for (const char* name : {"hiking", "cycling", "music", "winter-sports"})
      assert(!contains(wire.data(),size,name));
    assert(rx.decode(wire.data(),size,listening,2,now,out));
    handheld::Observations<4> nearby;
    assert(nearby.observe(out.local_payload.data(),out.size,now,out.sent_at));
    assert(nearby.count("hiking",now)==1 && nearby.count("cycling",now)==1);
    assert(!nearby.count("music",now) && !nearby.count("winter-sports",now));
    header(frame,1,52);
    frame[16]=0;
    assert(tx.encode(frame,17,nullptr,now+1,prefix,wire.data(),wire.size(),size));
    assert(rx.decode(wire.data(),size,listening,2,now+1,out));
    assert(nearby.observe(out.local_payload.data(),out.size,now+1,out.sent_at));
    assert(!nearby.count("hiking",now+1) && !nearby.count("cycling",now+1));
    header(frame,6,53);
    std::memset(frame+16,0x77,32);
    std::uint8_t id[32];
    Sha256::digest(frame+16,32,id);
    std::memcpy(frame+4,id,8);
    frame[48]=88;frame[49]=2;
    std::memcpy(frame+50,selected.bytes,selected.size);
    assert(tx.encode(frame,50+selected.size,nullptr,now,prefix,wire.data(),wire.size(),size));
    assert(rx.decode(wire.data(),size,listening,2,now,out));
    assert(out.local_payload[50]==2 && out.local_payload[48]==88 && out.local_payload[49]==2);
  }
  std::uint8_t identity[80]{},fingerprint[32]{};header(identity,6,9);
  std::memset(identity+16,0x77,32);Sha256::digest(identity+16,32,fingerprint);
  std::memcpy(identity+4,fingerprint,8);identity[48]=88;identity[49]=2;identity[50]=1;identity[51]=6;std::memcpy(identity+52,"hiking",6);
  assert(tx.encode(identity,58,nullptr,now,prefix,wire.data(),wire.size(),size));
  assert(size==143 && !contains(wire.data(),size,"hiking"));
  assert(rx.decode(wire.data(),size,listening,2,now,out));
  assert(out.size==58 && std::memcmp(out.local_payload.data(),identity,58)==0);
  assert(!wrong.decode(wire.data(),size,listening,2,now,out));
  assert(!rx.decode(wire.data(),size,listening+1,1,now,out));
  FILE* identity_vector=std::fopen("private-identity-vector.bin","wb");assert(identity_vector);
  std::fwrite(wire.data(),1,size,identity_vector);std::fclose(identity_vector);
  wire[40]^=1;assert(!rx.decode(wire.data(),size,listening,2,now,out));wire[40]^=1;
  identity[48]=255;identity[49]=255;assert(!tx.encode(identity,58,nullptr,now,prefix,wire.data(),wire.size(),size));identity[48]=88;identity[49]=2;
  identity[4]^=1;assert(!tx.encode(identity,58,nullptr,now,prefix,wire.data(),wire.size(),size));
  std::uint8_t discovery[128]{};header(discovery,1,1);discovery[16]=2;discovery[17]=6;
  std::memcpy(discovery+18,"hiking",6);discovery[24]=12;std::memcpy(discovery+25,"secret-trail",12);
  assert(tx.encode(discovery,37,nullptr,now,prefix,wire.data(),wire.size(),size));
  assert(size==109 && !contains(wire.data(),size,"hiking") && !contains(wire.data(),size,"secret-trail"));
  assert(rx.decode(wire.data(),size,listening,2,now,out));
  assert(out.local_payload[16]==1 && contains(out.local_payload.data(),out.size,"hiking"));
  assert(!contains(out.local_payload.data(),out.size,"secret-trail"));
  assert(!wrong.decode(wire.data(),size,listening,2,now,out));
  assert(!rx.decode(wire.data(),size,listening,2,now+121,out));
  assert(!rx.decode(wire.data(),size,listening,2,now-121,out));
  for(int i: {3,4,12,16,17,21,28,29,92,108}){
    auto changed=wire;changed[i]^=1;assert(!rx.decode(changed.data(),size,listening,2,now,out));
  }
  std::uint8_t chat[159]{};header(chat,2,2);chat[16]=21;chat[17]=120;
  std::memcpy(chat+18,"Node 0102030405060708",21);std::memset(chat+39,'x',120);
  assert(tx.encode(chat,sizeof(chat),"hiking",now,prefix,wire.data(),wire.size(),size));
  assert(size==165 && !contains(wire.data(),size,"hiking"));
  assert(rx.decode(wire.data(),size,listening,2,now,out));
  assert(out.size==159 && std::memcmp(chat,out.local_payload.data(),159)==0);
  const auto id=out.packet_id;
  assert(rx.decode(wire.data(),size,listening,2,now,out) && out.packet_id==id);
  // A listener did not need to advertise or perform a handshake to decrypt.
  assert(!rx.decode(wire.data(),size,listening+1,1,now,out));
  auto altered=wire;altered[size-1]^=1;
  assert(!rx.decode(altered.data(),size,listening,2,now,out) && out.size==0);
  FILE* vector=std::fopen("private-chat-vector.bin","wb");assert(vector);
  assert(std::fwrite(wire.data(),1,size,vector)==size);std::fclose(vector);
  PrivateTagProtocol rotated;assert(rotated.set_material(bad,8));
  auto old_wire=wire;const auto old_size=size;const auto old_id=id;
  assert(rotated.encode(chat,sizeof(chat),"hiking",now,prefix,wire.data(),wire.size(),size));
  assert(rotated.decode(wire.data(),size,listening,2,now,out)&&out.packet_id==old_id);
  assert(wire!=old_wire); // same logical id, distinct key/ciphertext
  assert(!rx.decode(wire.data(),size,listening,2,now,out));
  assert(!rotated.decode(old_wire.data(),old_size,listening,2,now,out));
  std::uint8_t heat[128]{};header(heat,5,3);heat[16]=1;heat[17]=0;
  heat[18]=0x20;heat[19]=0x03;heat[20]=0xa4;heat[21]=0x06;heat[22]=2;heat[23]=6;
  std::memcpy(heat+24,"hiking",6);heat[30]=12;std::memcpy(heat+31,"secret-trail",12);
  assert(tx.encode(heat,43,nullptr,now,prefix,wire.data(),wire.size(),size));
  assert(size==115 && !contains(wire.data(),size,"hiking") && !contains(wire.data(),size,"secret-trail"));
  assert(rx.decode(wire.data(),size,listening,2,now,out));
  assert(out.local_payload[16]==1 && out.local_payload[22]==1);
  assert(contains(out.local_payload.data(),out.size,"hiking"));
  assert(rx.decode(wire.data(),size,listening+1,1,now,out) && out.size==17 && out.local_payload[16]==0);
  heat[16]=0;header(heat,5,4);
  assert(tx.encode(heat,17,nullptr,now,prefix,wire.data(),wire.size(),size));
  assert(rx.decode(wire.data(),size,listening,2,now,out) && out.size==17);
  tx.clear();assert(!tx.encode(chat,sizeof(chat),"hiking",now,prefix,wire.data(),wire.size(),size));
  std::uint8_t device_seed[32]{},pub[32]{},idbytes[16]{},proof[169]{};
  std::memset(device_seed,0x33,32);std::memset(pub,0x55,32);std::memset(idbytes,0x66,16);
  assert(RecoveryCredentialProof::create(device_seed,"0011223344556677","MIOHERE-FI-2612-000001",2,pub,idbytes,proof,sizeof(proof),size));
  assert(RecoveryCredentialProof::verify(device_seed,"0011223344556677",proof,size));
  assert(!RecoveryCredentialProof::verify(device_seed,"8899AABBCCDDEEFF",proof,size));
  proof[21]^=1;assert(!RecoveryCredentialProof::verify(device_seed,"0011223344556677",proof,size));proof[21]^=1;
  vector=std::fopen("recovery-proof-vector.bin","wb");assert(vector);
  assert(std::fwrite(proof,1,size,vector)==size);std::fclose(vector);
}
