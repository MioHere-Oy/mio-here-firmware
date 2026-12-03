#pragma once
#include <array>
#include <cstring>
#include <stdint.h>
#include "ihere/storage/key_record_codec.hpp"

class MioHereMaintenanceFramer {
 public:
  static constexpr size_t kMaxPayload = 514;
  bool collecting() const { return used_!=0; }
  void reset() { used_=0; expected_=0; std::memset(bytes_.data(),0,bytes_.size()); }
  bool feed(uint8_t byte) {
    static const uint8_t magic[4]={0x43,0x4d,0x48,0x49}; // uint32 LE 0x49484D43
    if (used_<4) {
      if (byte==magic[used_]) bytes_[used_++]=byte;
      else { reset(); if(byte==magic[0]) bytes_[used_++]=byte; }
      return false;
    }
    if (used_>=bytes_.size()) { reset(); return false; }
    bytes_[used_++]=byte;
    if (used_==8) {
      const size_t length=size_t(bytes_[6]) | (size_t(bytes_[7])<<8);
      if (bytes_[4]!=1 || length>kMaxPayload) { reset(); return false; }
      expected_=8+length+4;
    }
    if (expected_ && used_==expected_) {
      const auto pos=expected_-4;
      const uint32_t crc=uint32_t(bytes_[pos]) | (uint32_t(bytes_[pos+1])<<8) |
          (uint32_t(bytes_[pos+2])<<16) | (uint32_t(bytes_[pos+3])<<24);
      if (crc!=ihere::storage::KeyRecordCodec::crc32(bytes_.data(),pos)) { reset(); return false; }
      return true;
    }
    return false;
  }
  uint8_t command() const { return bytes_[5]; }
  const uint8_t* payload() const { return bytes_.data()+8; }
  size_t length() const { return size_t(bytes_[6]) | (size_t(bytes_[7])<<8); }
 private:
  std::array<uint8_t,8+kMaxPayload+4> bytes_{};
  size_t used_{0}, expected_{0};
};
