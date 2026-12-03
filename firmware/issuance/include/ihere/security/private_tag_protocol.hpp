#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace ihere::security {
struct PrivateTagName { char text[17]{}; };
struct PrivateTagDecoded {
  std::array<std::uint8_t,160> local_payload{};
  std::size_t size{0};
  PrivateTagName channel;
  std::array<std::uint8_t,16> packet_id{};
  std::uint32_t sent_at{0};
};

// V2 air data uses 29 header bytes + 120 text bytes + 16 AEAD tag bytes =
// 165 bytes, exactly the pinned MeshCore binary business payload limit.
// Local v1 representation remains confined to the authenticated BLE link.
class PrivateTagProtocol {
 public:
  static constexpr std::size_t kMaxWireSize=165;
  static constexpr std::size_t kHeaderSize=29;
  bool set_material(const std::uint8_t schedule_seed[32],std::uint32_t schedule_id);
  void clear();
  bool encode(const std::uint8_t* local,std::size_t size,const char* chat_tag,
              std::uint32_t phone_time,const std::uint8_t random_prefix[8],
              std::uint8_t* wire,std::size_t capacity,std::size_t& written) const;
  bool decode(const std::uint8_t* wire,std::size_t size,const PrivateTagName* listening,
              std::size_t count,std::uint32_t phone_time,PrivateTagDecoded& out) const;
  static bool valid_tag(const char* name);
 private:
  bool derive(const char* domain,const std::uint8_t* context,std::size_t count,
              std::uint8_t out[32]) const;
  void token(const std::uint8_t* header,std::uint8_t slot,const char* tag,
             std::uint8_t out[16]) const;
  void padding(const std::uint8_t* header,std::uint8_t slot,std::uint8_t out[16]) const;
  std::size_t match(const std::uint8_t* header,const std::uint8_t* tokens,
                    const PrivateTagName* tags,std::size_t count,
                    std::array<PrivateTagName,4>& found) const;
  std::array<std::uint8_t,32> seed_{};
  std::uint32_t schedule_id_{0};
  bool valid_{false};
};
}
