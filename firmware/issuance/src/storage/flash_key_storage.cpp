#include "ihere/storage/flash_key_storage.hpp"
#include <cstring>

namespace ihere::storage {
bool FlashKeyStorage::reset_derived_authorization() {
  return flash_.erase(slot_offset(RecordType::Authorization,0),kSlotSize*kSlotsPerRecord);
}
bool FlashKeyStorage::discard_unverified_material(RecordType type) {
  if(type!=RecordType::DeviceMaterial&&type!=RecordType::KeySchedule)return false;
  return flash_.erase(slot_offset(type,0),kSlotSize*kSlotsPerRecord);
}
namespace {
std::uint8_t index_of(RecordType type) { return static_cast<std::uint8_t>(type); }

void put_u32(std::uint8_t* out, std::uint32_t value) {
  out[0] = static_cast<std::uint8_t>(value);
  out[1] = static_cast<std::uint8_t>(value >> 8);
  out[2] = static_cast<std::uint8_t>(value >> 16);
  out[3] = static_cast<std::uint8_t>(value >> 24);
}

std::uint32_t get_u32(const std::uint8_t* in) {
  return static_cast<std::uint32_t>(in[0]) |
         (static_cast<std::uint32_t>(in[1]) << 8) |
         (static_cast<std::uint32_t>(in[2]) << 16) |
         (static_cast<std::uint32_t>(in[3]) << 24);
}
}  // namespace

FlashKeyStorage::FlashKeyStorage(FlashBlockDevice& flash, diagnostics::Logger* logger)
    : flash_(flash), logger_(logger) {}

std::size_t FlashKeyStorage::slot_offset(RecordType type, std::uint8_t slot) const {
  return (index_of(type) * kSlotsPerRecord + slot) * kSlotSize;
}

bool FlashKeyStorage::read_marker(std::size_t offset, std::uint32_t& value) const {
  std::uint8_t raw[kMarkerSize]{};
  if (!flash_.read(offset, raw, sizeof(raw))) return false;
  value = get_u32(raw);
  return true;
}

bool FlashKeyStorage::write_marker(std::size_t offset, std::uint32_t value) {
  std::uint8_t raw[kMarkerSize]{};
  put_u32(raw, value);
  return flash_.program(offset, raw, sizeof(raw));
}

bool FlashKeyStorage::decode_slot(RecordType type, std::uint8_t slot,
                                  std::uint8_t* buffer, std::size_t buffer_size,
                                  KeyRecordView& view) const {
  if (buffer == nullptr || buffer_size < kSlotSize - kMarkerSize) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "flash_storage.decode.buffer_failed");
    }
    return false;
  }
  const auto offset = slot_offset(type, slot) + kMarkerSize;
  if (!flash_.read(offset, buffer, kSlotSize - kMarkerSize)) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "flash_storage.decode.read_failed");
      logger_->field_u32(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                         "decode_offset", static_cast<std::uint32_t>(offset));
    }
    return false;
  }
  const auto error = KeyRecordCodec::decode(buffer, kSlotSize - kMarkerSize, type, view, logger_);
  if (error != KeyRecordDecodeError::None && logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                   "flash_storage.decode.record_failed");
    logger_->field_u32(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                       "decode_error", static_cast<std::uint8_t>(error));
  }
  return error == KeyRecordDecodeError::None;
}

std::uint8_t FlashKeyStorage::select_active_slot(RecordType type, KeyRecordView* view) const {
  std::uint8_t best = 0xFF;
  KeyRecordView best_view{};
  for (std::uint8_t slot = 0; slot < kSlotsPerRecord; ++slot) {
    std::uint32_t marker = 0;
    if (!read_marker(slot_offset(type, slot), marker) || marker != kActiveMarker) continue;
    KeyRecordView candidate{};
    if (!decode_slot(type, slot, scratch_.data(), scratch_.size(), candidate)) continue;
    if (best == 0xFF || candidate.header.version >= best_view.header.version) {
      best = slot;
      best_view = candidate;
    }
  }
  if (view != nullptr && best != 0xFF) *view = best_view;
  return best;
}

RecordStatus FlashKeyStorage::status(RecordType type) const {
  KeyRecordView view{};
  const auto slot = select_active_slot(type, &view);
  return RecordStatus{slot != 0xFF,
                      slot != 0xFF ? view.header.version : 0,
                      slot != 0xFF ? view.payload_size : 0};
}

bool FlashKeyStorage::read(RecordType type, std::uint8_t* out, std::size_t capacity,
                           std::size_t& written) const {
  written = 0;
  KeyRecordView view{};
  const auto slot = select_active_slot(type);
  if (slot == 0xFF || !decode_slot(type, slot, scratch_.data(), scratch_.size(), view)) return false;
  if (out == nullptr || capacity < view.payload_size) return false;
  std::memcpy(out, view.payload, view.payload_size);
  written = view.payload_size;
  return true;
}

bool FlashKeyStorage::read_previous_schedule(std::uint8_t* out,std::size_t capacity,
    std::size_t& written,std::uint32_t& version) const {
  written=0;version=0;const auto type=RecordType::KeySchedule;
  KeyRecordView current{};const auto active=select_active_slot(type,&current);
  if(active==0xff)return false;
  const auto current_version=current.header.version;
  const std::uint8_t other=active==0?1:0;std::uint32_t marker=0;KeyRecordView previous{};
  if(!read_marker(slot_offset(type,other),marker)||marker!=kActiveMarker||
      !decode_slot(type,other,scratch_.data(),scratch_.size(),previous)||
      previous.header.version>=current_version||!out||capacity<previous.payload_size)return false;
  std::memcpy(out,previous.payload,previous.payload_size);written=previous.payload_size;
  version=previous.header.version;return true;
}
bool FlashKeyStorage::stage(RecordType type, std::uint32_t version,
                            const std::uint8_t* data, std::size_t size) {
  const auto active = select_active_slot(type);
  const std::uint8_t target = active == 0 ? 1 : 0;
  const auto base = slot_offset(type, target);
  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                   "flash_storage.stage.start");
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                       "slot_offset", static_cast<std::uint32_t>(base));
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                       "target_slot", target);
  }
  std::size_t written = 0;
  if (!KeyRecordCodec::encode(type, version, data, size, scratch_.data(), scratch_.size(),
                              written, logger_)) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "flash_storage.stage.encode_failed");
    }
    return false;
  }
  if (!flash_.erase(base, kSlotSize)) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "flash_storage.stage.erase_failed");
    }
    return false;
  }
  if (!flash_.program(base + kMarkerSize, scratch_.data(), written)) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "flash_storage.stage.program_failed");
    }
    return false;
  }
  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                   "flash_storage.stage.ok");
  }
  return true;
}

bool FlashKeyStorage::commit(RecordType type) {
  const auto active = select_active_slot(type);
  const std::uint8_t target = active == 0 ? 1 : 0;
  KeyRecordView view{};
  if (!decode_slot(type, target, scratch_.data(), scratch_.size(), view)) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "flash_storage.commit.decode_failed");
    }
    return false;
  }
  const auto target_base = slot_offset(type, target);
  if (!write_marker(target_base, kActiveMarker)) {
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Error, diagnostics::LogCategory::Storage,
                     "flash_storage.commit.marker_failed");
    }
    return false;
  }
  if (active != 0xFF) {
    // Keep the previous committed slot intact until the next recovery pass.
    // This makes commit power-loss safe and avoids a second blocking erase in
    // the provisioning response path. The next stage/recover operation will
    // reclaim the stale slot after the new marker is durable.
    if (logger_ != nullptr) {
      logger_->event(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                     "flash_storage.old_slot_deferred");
      logger_->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                         "old_slot", active);
    }
  }
  if (logger_ != nullptr) {
    logger_->event(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                   "flash_storage.commit.ok");
    logger_->field_u32(diagnostics::LogLevel::Info, diagnostics::LogCategory::Storage,
                       "active_slot", target);
  }
  return true;
}

void FlashKeyStorage::recover() {
  for (std::uint8_t t = 0; t < kRecordTypes; ++t) {
    const auto type = static_cast<RecordType>(t);
    const auto active = select_active_slot(type);
    for (std::uint8_t slot = 0; slot < kSlotsPerRecord; ++slot) {
      std::uint32_t marker = 0;
      read_marker(slot_offset(type, slot), marker);
      // A previous signed network generation is intentionally retained for
      // bounded rollover. Its signature and overlap are checked by the wrapper.
      if(type==RecordType::KeySchedule&&marker==kActiveMarker)continue;
      if (slot != active && marker != kEmptyMarker) {
        flash_.erase(slot_offset(type, slot), kSlotSize);
      }
    }
    if (logger_ != nullptr) {
      logger_->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                         "flash_storage.recover_type", t);
      logger_->field_u32(diagnostics::LogLevel::Debug, diagnostics::LogCategory::Storage,
                         "flash_storage.recover_active", active);
    }
  }
}
}  // namespace ihere::storage
