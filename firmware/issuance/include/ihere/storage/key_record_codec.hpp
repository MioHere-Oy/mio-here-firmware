#pragma once
#include <cstddef>
#include <cstdint>
#include "ihere/diagnostics/logger.hpp"
#include "ihere/storage/key_storage.hpp"

namespace ihere::storage {
enum class KeyRecordDecodeError : std::uint8_t {
  None,
  TooSmall,
  BadMagic,
  BadFormat,
  TypeMismatch,
  LengthOverflow,
  BadCommit,
  BadCrc
};

struct KeyRecordHeader {
  std::uint32_t magic{0};
  std::uint16_t format_version{1};
  RecordType type{RecordType::DeviceMaterial};
  std::uint32_t version{0};
  std::uint32_t length{0};
  std::uint32_t crc32{0};
  std::uint32_t commit_marker{0};
};

struct KeyRecordView {
  KeyRecordHeader header{};
  const std::uint8_t* payload{nullptr};
  std::size_t payload_size{0};
};

class KeyRecordCodec {
 public:
  static constexpr std::uint32_t kMagic = 0x49484B52;       // IHKR
  static constexpr std::uint32_t kCommitMarker = 0xC0AA17ED;
  static constexpr std::uint16_t kFormatVersion = 1;
  static constexpr std::size_t kHeaderSize = 24;

  static std::uint32_t crc32(const std::uint8_t* data, std::size_t size);
  static std::size_t encoded_size(std::size_t payload_size) {
    return kHeaderSize + payload_size;
  }
  static bool encode(RecordType type, std::uint32_t version,
                     const std::uint8_t* payload, std::size_t payload_size,
                     std::uint8_t* out, std::size_t capacity,
                     std::size_t& written,
                     diagnostics::Logger* logger = nullptr);
  static KeyRecordDecodeError decode(const std::uint8_t* data, std::size_t size,
                                     RecordType expected_type,
                                     KeyRecordView& out,
                                     diagnostics::Logger* logger = nullptr);
};
}  // namespace ihere::storage
