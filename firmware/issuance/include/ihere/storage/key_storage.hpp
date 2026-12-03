#pragma once
#include <cstddef>
#include <cstdint>

namespace ihere::storage {
enum class RecordType : std::uint8_t { DeviceMaterial, KeySchedule, Authorization, ProductSettings };
struct RecordStatus { bool valid; std::uint32_t version; std::size_t length; };

class KeyStorage {
 public:
  virtual ~KeyStorage() = default;
  virtual RecordStatus status(RecordType type) const = 0;
  virtual bool read(RecordType type, std::uint8_t* out, std::size_t capacity,
                    std::size_t& written) const = 0;
  virtual bool stage(RecordType type, std::uint32_t version,
                     const std::uint8_t* data, std::size_t size) = 0;
  virtual bool commit(RecordType type) = 0;
  virtual void recover() = 0;
  // Derived, unsigned cache only. Never clears signed device/network material.
  virtual bool reset_derived_authorization() { return false; }
  virtual bool read_previous_schedule(std::uint8_t*,std::size_t,std::size_t&,std::uint32_t&) const { return false; }
  virtual bool discard_unverified_material(RecordType) { return false; }
};
}  // namespace ihere::storage
