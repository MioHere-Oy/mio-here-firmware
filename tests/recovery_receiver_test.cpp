#include "ihere/security/recovery_receiver.hpp"
#include "issuance_test_vectors.h"
#include <array>
#include <cassert>
#include <cstring>
using ihere::security::RecoveryReceiver;
void test_recovery_receiver(){
  RecoveryReceiver receiver;
  std::array<std::uint8_t,69> request{};
  std::array<std::uint8_t,1024> plain{};
  std::size_t n=777;
  auto begin=[&](std::uint32_t now=100){
    assert(receiver.begin("0011223344556677",recovery_entropy,now,request.data()));
    assert(std::memcmp(request.data(),recovery_request,request.size())==0);
  };
  begin();assert(receiver.open(recovery_sealed,sizeof(recovery_sealed),110,plain.data(),plain.size(),n));
  assert(n==sizeof(recovery_plain)&&std::memcmp(plain.data(),recovery_plain,n)==0);
  assert(!receiver.open(recovery_sealed,sizeof(recovery_sealed),111,plain.data(),plain.size(),n)&&n==0);
  for(const auto index:{0u,4u,5u,21u,37u,69u,81u,83u,unsigned(sizeof(recovery_sealed)-1)}){
    std::array<std::uint8_t,sizeof(recovery_sealed)> bad{};
    std::memcpy(bad.data(),recovery_sealed,bad.size());bad[index]^=1;begin();plain.fill(0);
    assert(!receiver.open(bad.data(),bad.size(),101,plain.data(),plain.size(),n)&&n==0);
    // A failed attempt consumes the request as well.
    assert(!receiver.open(recovery_sealed,sizeof(recovery_sealed),102,plain.data(),plain.size(),n));
  }
  begin();assert(!receiver.open(recovery_sealed,sizeof(recovery_sealed),120100,plain.data(),plain.size(),n));
  begin(0xFFFFFF00);assert(receiver.open(recovery_sealed,sizeof(recovery_sealed),100,plain.data(),plain.size(),n));
  begin();assert(!receiver.open(recovery_sealed,sizeof(recovery_sealed),101,plain.data(),1,n));
  std::array<std::uint8_t,sizeof(recovery_sealed)> low{};
  std::memcpy(low.data(),recovery_sealed,low.size());std::memset(low.data()+37,0,32);
  begin();assert(!receiver.open(low.data(),low.size(),101,plain.data(),plain.size(),n));
  std::array<std::uint8_t,48> zero{};
  assert(!receiver.begin("0011223344556677",zero.data(),100,request.data()));
  assert(!receiver.begin("wrong-uid",recovery_entropy,100,request.data()));
}
