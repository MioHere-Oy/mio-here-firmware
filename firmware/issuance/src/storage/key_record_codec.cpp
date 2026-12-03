#include "ihere/storage/key_record_codec.hpp"
#include <cstring>

namespace ihere::storage {
namespace {
void write_u16(std::uint8_t* out, std::uint16_t value) {
  out[0] = static_cast<std::uint8_t>(value);
  out[1] = static_cast<std::uint8_t>(value >> 8);
}

void write_u32(std::uint8_t* out, std::uint32_t value) {
  out[0] = static_cast<std::uint8_t>(value);
  out[1] = static_cast<std::uint8_t>(value >> 8);
  out[2] = static_cast<std::uint8_t>(value >> 16);
  out[3] = static_cast<std::uint8_t>(value >> 24);
}

std::uint16_t read_u16(const std::uint8_t* in) {
  return static_cast<std::uint16_t>(in[0] | (in[1] << 8));
}

std::uint32_t read_u32(const std::uint8_t* in) {
  return static_cast<std::uint32_t>(in[0]) |
         (static_cast<std::uint32_t>(in[1]) << 8) |
         (static_cast<std::uint32_t>(in[2]) << 16) |
         (static_cast<std::uint32_t>(in[3]) << 24);
}

void log_header(const KeyRecordHeader& h, diagnostics::Logger* logger) {
  if (logger == nullptr) return;
  logger->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                    "record_type", static_cast<std::uint8_t>(h.type));
  logger->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                    "record_version", h.version);
  logger->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                    "record_length", h.length);
  logger->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                    "record_crc32", h.crc32);
  logger->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                    "commit_marker", h.commit_marker);
}
}  // namespace

std::uint32_t KeyRecordCodec::crc32(const std::uint8_t* data, std::size_t size) {
  std::uint32_t crc = 0xFFFFFFFFu;
  for (std::size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (std::uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
  }
  return ~crc;
}

bool KeyRecordCodec::encode(RecordType type, std::uint32_t version,
                            const std::uint8_t* payload, std::size_t payload_size,
                            std::uint8_t* out, std::size_t capacity,
                            std::size_t& written,
                            diagnostics::Logger* logger) {
  written = 0;
  if (logger != nullptr) {
    logger->event(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                  "key_record.encode.start");
    logger->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                      "payload_size", static_cast<std::uint32_t>(payload_size));
    logger->hex(diagnostics::LogLevel::Trace, diagnostics::LogCategory::Storage,
                "payload", payload, payload_size);
  }
  if (out == nullptr || payload == nullptr || capacity < encoded_size(payload_size)) {
    if (logger != nullptr) {
      logger->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                    "key_record.encode.capacity_failed");
    }
    return false;
  }

  const auto crc = crc32(payload, payload_size);
  write_u32(out + 0, kMagic);
  write_u16(out + 4, kFormatVersion);
  out[6] = static_cast<std::uint8_t>(type);
  out[7] = 0;
  write_u32(out + 8, version);
  write_u32(out + 12, static_cast<std::uint32_t>(payload_size));
  write_u32(out + 16, crc);
  write_u32(out + 20, kCommitMarker);
  std::memcpy(out + kHeaderSize, payload, payload_size);
  written = encoded_size(payload_size);

  if (logger != nullptr) {
    KeyRecordHeader header{kMagic, kFormatVersion, type, version,
                           static_cast<std::uint32_t>(payload_size), crc, kCommitMarker};
    log_header(header, logger);
    logger->hex(diagnostics::LogLevel::Trace, diagnostics::LogCategory::Storage,
                "encoded_record", out, written);
  }
  return true;
}

KeyRecordDecodeError KeyRecordCodec::decode(const std::uint8_t* data, std::size_t size,
                                            RecordType expected_type,
                                            KeyRecordView& out,
                                            diagnostics::Logger* logger) {
  out = {};
  if (logger != nullptr) {
    logger->event(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                  "key_record.decode.start");
    logger->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                      "record_size", static_cast<std::uint32_t>(size));
    logger->hex(diagnostics::LogLevel::Trace, diagnostics::LogCategory::Storage,
                "encoded_record", data, size);
  }
  if (data == nullptr || size < kHeaderSize) return KeyRecordDecodeError::TooSmall;

  KeyRecordHeader h{};
  h.magic = read_u32(data + 0);
  h.format_version = read_u16(data + 4);
  h.type = static_cast<RecordType>(data[6]);
  h.version = read_u32(data + 8);
  h.length = read_u32(data + 12);
  h.crc32 = read_u32(data + 16);
  h.commit_marker = read_u32(data + 20);
  log_header(h, logger);

  if (h.magic != kMagic) return KeyRecordDecodeError::BadMagic;
  if (h.format_version != kFormatVersion) return KeyRecordDecodeError::BadFormat;
  if (h.type != expected_type) return KeyRecordDecodeError::TypeMismatch;
  if (h.commit_marker != kCommitMarker) return KeyRecordDecodeError::BadCommit;
  if (h.length > size - kHeaderSize) return KeyRecordDecodeError::LengthOverflow;

  const auto* payload = data + kHeaderSize;
  const auto actual_crc = crc32(payload, h.length);
  if (actual_crc != h.crc32) {
    if (logger != nullptr) {
      logger->field_u32(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                        "actual_crc32", actual_crc);
    }
    return KeyRecordDecodeError::BadCrc;
  }

  out.header = h;
  out.payload = payload;
  out.payload_size = h.length;
  if (logger != nullptr) {
    logger->event(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                  "key_record.decode.ok");
  }
  return KeyRecordDecodeError::None;
}
}  // namespace ihere::storage
