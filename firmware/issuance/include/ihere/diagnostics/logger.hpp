#pragma once
#include <cstddef>
#include <cstdint>

namespace ihere::diagnostics {
enum class LogLevel : std::uint8_t { Error, Warn, Info, Debug, Trace, Secret };
enum class LogCategory : std::uint8_t {
  System,
  Ui,
  Tag,
  Protocol,
  Discovery,
  Radio,
  Crypto,
  Signature,
  Storage,
  Auth
};

class Logger {
 public:
  virtual ~Logger() = default;
  virtual bool enabled(LogLevel level, LogCategory category) const = 0;
  virtual void event(LogLevel level, LogCategory category, const char* name) = 0;
  virtual void field(LogLevel level, LogCategory category,
                     const char* key, const char* value) = 0;
  virtual void field_u32(LogLevel level, LogCategory category,
                         const char* key, std::uint32_t value) = 0;
  virtual void field_i32(LogLevel level, LogCategory category,
                         const char* key, std::int32_t value) = 0;
  virtual void field_bool(LogLevel level, LogCategory category,
                          const char* key, bool value) = 0;
  virtual void hex(LogLevel level, LogCategory category, const char* key,
                   const std::uint8_t* data, std::size_t size) = 0;
};

class NullLogger final : public Logger {
 public:
  bool enabled(LogLevel, LogCategory) const override { return false; }
  void event(LogLevel, LogCategory, const char*) override {}
  void field(LogLevel, LogCategory, const char*, const char*) override {}
  void field_u32(LogLevel, LogCategory, const char*, std::uint32_t) override {}
  void field_i32(LogLevel, LogCategory, const char*, std::int32_t) override {}
  void field_bool(LogLevel, LogCategory, const char*, bool) override {}
  void hex(LogLevel, LogCategory, const char*, const std::uint8_t*, std::size_t) override {}
};

class MemoryLogger final : public Logger {
 public:
  struct Entry {
    LogLevel level{LogLevel::Info};
    LogCategory category{LogCategory::System};
    char message[96]{};
  };

  bool enabled(LogLevel level, LogCategory) const override;
  void event(LogLevel level, LogCategory category, const char* name) override;
  void field(LogLevel level, LogCategory category,
             const char* key, const char* value) override;
  void field_u32(LogLevel level, LogCategory category,
                 const char* key, std::uint32_t value) override;
  void field_i32(LogLevel level, LogCategory category,
                 const char* key, std::int32_t value) override;
  void field_bool(LogLevel level, LogCategory category,
                  const char* key, bool value) override;
  void hex(LogLevel level, LogCategory category, const char* key,
           const std::uint8_t* data, std::size_t size) override;

  void set_min_level(LogLevel level) { min_level_ = level; }
  void set_secret_enabled(bool enabled) { secret_enabled_ = enabled; }
  std::uint8_t count() const { return count_; }
  const Entry& entry(std::uint8_t index) const { return entries_[index]; }

 private:
  static constexpr std::uint8_t kMaxEntries = 64;
  void append(LogLevel level, LogCategory category, const char* text);

  Entry entries_[kMaxEntries]{};
  std::uint8_t count_{0};
  LogLevel min_level_{LogLevel::Info};
  bool secret_enabled_{false};
};
}  // namespace ihere::diagnostics
