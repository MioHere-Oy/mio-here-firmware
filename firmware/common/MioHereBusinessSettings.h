#pragma once
#include <cstddef>
#include <cstdint>

// Business routing only: this record cannot carry frequency, modulation, power,
// airtime/duty limits, locations, contacts, passwords or key material.
struct MioHereBusinessSettings {
  static constexpr std::size_t wireSize = 9;
  std::uint8_t floodMaxHops = 64;
  std::uint8_t pathHashBytes = 1;
  std::uint16_t rxDelayMilli = 0;
  std::uint16_t floodTxDelayMilli = 500;
  std::uint16_t directTxDelayMilli = 200;

  bool valid() const {
    return floodMaxHops >= 1 && floodMaxHops <= 64 &&
      pathHashBytes >= 1 && pathHashBytes <= 3 && rxDelayMilli <= 20000 &&
      floodTxDelayMilli <= 2000 && directTxDelayMilli <= 2000;
  }
  bool operator==(const MioHereBusinessSettings& v) const {
    return floodMaxHops == v.floodMaxHops && pathHashBytes == v.pathHashBytes &&
      rxDelayMilli == v.rxDelayMilli && floodTxDelayMilli == v.floodTxDelayMilli &&
      directTxDelayMilli == v.directTxDelayMilli;
  }
  bool operator!=(const MioHereBusinessSettings& v) const { return !(*this == v); }
  void encode(std::uint8_t out[wireSize]) const {
    out[0] = 1; out[1] = floodMaxHops; out[2] = pathHashBytes;
    put16(out + 3, rxDelayMilli); put16(out + 5, floodTxDelayMilli);
    put16(out + 7, directTxDelayMilli);
  }
  static bool decode(const std::uint8_t* data, std::size_t size, MioHereBusinessSettings& out) {
    if (!data || size != wireSize || data[0] != 1) return false;
    MioHereBusinessSettings next;
    next.floodMaxHops = data[1]; next.pathHashBytes = data[2];
    next.rxDelayMilli = get16(data + 3); next.floodTxDelayMilli = get16(data + 5);
    next.directTxDelayMilli = get16(data + 7);
    if (!next.valid()) return false;
    out = next; return true;
  }
  template<class Prefs> static MioHereBusinessSettings read(const Prefs& p) {
    MioHereBusinessSettings v;
    v.floodMaxHops = p.getFloodMax(); v.pathHashBytes = p.path_hash_mode + 1;
    v.rxDelayMilli = scaled(p.rx_delay_base);
    v.floodTxDelayMilli = scaled(p.tx_delay_factor);
    v.directTxDelayMilli = scaled(p.direct_tx_delay_factor);
    return v;
  }
  template<class Prefs> void apply(Prefs& p) const {
    p.setFloodMax(floodMaxHops); p.path_hash_mode = pathHashBytes - 1;
    p.rx_delay_base = rxDelayMilli / 1000.0f;
    p.tx_delay_factor = floodTxDelayMilli / 1000.0f;
    p.direct_tx_delay_factor = directTxDelayMilli / 1000.0f;
  }
private:
  static std::uint16_t get16(const std::uint8_t* p) { return p[0] | std::uint16_t(p[1]) << 8; }
  static void put16(std::uint8_t* p, std::uint16_t v) { p[0] = v; p[1] = v >> 8; }
  static std::uint16_t scaled(float value) {
    return value >= 0 && value <= 65.0f ? std::uint16_t(value * 1000.0f + 0.5f) : 65535;
  }
};
