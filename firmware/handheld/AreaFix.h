#pragma once
#include "Heatmap.h"
namespace handheld {
// One-shot acquisition. No timestamp or raw position accessor.
class AreaFix {
  char sentence[96]{};
  unsigned used = 0;
  uint32_t started = 0;
  uint8_t scale = 0;
  Area cell{};
  static int hex(char c) {
    if (c >= '0' && c <= '9')
      return c - '0';
    if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
    return -1;
  }
  static bool coordinate(const char *value, const char *side, bool lat,
                         double &result) {
    unsigned digits = lat ? 2 : 3;
    if (!side[0] || side[1] || !strchr(lat ? "NS" : "EW", side[0]))
      return false;
    unsigned len = strlen(value);
    if (len < digits + 4 || len > digits + 11 || value[digits + 2] != '.')
      return false;
    unsigned deg = 0;
    uint64_t min = 0, divisor = 1;
    for (unsigned i = 0; i < len; ++i) {
      if (i == digits + 2)
        continue;
      if (value[i] < '0' || value[i] > '9')
        return false;
      if (i < digits)
        deg = 10 * deg + value[i] - '0';
      else {
        min = 10 * min + value[i] - '0';
        if (i > digits + 2)
          divisor *= 10;
      }
    }
    if (min >= 60u * divisor)
      return false;
    result = deg + double(min) / (60.0 * divisor);
    if (result > (lat ? 90 : 180))
      return false;
    if (*side == 'S' || *side == 'W')
      result = -result;
    return true;
  }
  bool parse() {
    if (used < 12 || sentence[used - 3] != '*')
      return false;
    unsigned checksum = 0;
    for (unsigned i = 1; i < used - 3; i++)
      checksum ^= sentence[i];
    if (hex(sentence[used - 2]) != int(checksum >> 4) ||
        hex(sentence[used - 1]) != int(checksum & 15))
      return false;
    sentence[used - 3] = 0;
    char *fields[8] = {sentence};
    for (unsigned i = 1; i < 8; ++i) {
      char *comma = strchr(fields[i - 1], ',');
      if (!comma)
        return false;
      *comma = 0;
      fields[i] = comma + 1;
    }
    if ((strcmp(fields[0], "$GPGGA") && strcmp(fields[0], "$GNGGA")) ||
        (strcmp(fields[6], "1") && strcmp(fields[6], "2")))
      return false;
    double lat, lon;
    if (!coordinate(fields[2], fields[3], true, lat) ||
        !coordinate(fields[4], fields[5], false, lon))
      return false;
    cell = {scale, 0, 0};
    auto rows = cell.rows();
    cell.row = uint16_t((lat + 90) / 180 * rows);
    if (cell.row >= rows)
      cell.row = rows - 1;
    auto columns = cell.columns();
    cell.column = uint16_t((lon + 180) / 360 * columns);
    if (cell.column >= columns)
      cell.column = columns - 1;
    return true;
  }
  void clearLine() {
    volatile char *p = sentence;
    for (unsigned i = 0; i < sizeof(sentence); ++i)
      p[i] = 0;
    used = 0;
  }

public:
  enum State { Idle, Seeking, Preview };
  State state = Idle;
  void cancel() {
    clearLine();
    cell = {};
    state = Idle;
  }
  void begin(uint8_t level, uint32_t now) {
    cancel();
    if (level > 3)
      return;
    scale = level;
    started = now;
    state = Seeking;
  }
  bool expire(uint32_t now) {
    if (state == Idle ||
        uint32_t(now - started) < (state == Seeking ? 120000u : 60000u))
      return false;
    cancel();
    return true;
  }
  void read(char c, uint32_t now) {
    if (state != Seeking || expire(now))
      return;
    if (c == '$') {
      used = 0;
      sentence[used++] = c;
      return;
    }
    if (!used)
      return;
    if (c == '\r' || c == '\n') {
      if (parse()) {
        state = Preview;
        started = now;
      }
      clearLine();
      return;
    }
    if (c < 32 || c > 126 || used >= sizeof(sentence) - 1) {
      clearLine();
      return;
    }
    sentence[used++] = c;
  }
  // Caller supplies the common 16-byte radio header. Only the coarse grid
  // and explicitly chosen public Tag enter the payload.
  size_t encode(uint8_t (&packet)[40], const char *tag, uint32_t now) {
    if (expire(now) || state != Preview || !tag || !*tag || strlen(tag) > 16)
      return 0;
    packet[16] = 1;
    packet[17] = cell.scale;
    packet[18] = uint8_t(cell.row);
    packet[19] = uint8_t(cell.row >> 8);
    packet[20] = uint8_t(cell.column);
    packet[21] = uint8_t(cell.column >> 8);
    packet[22] = 1;
    packet[23] = strlen(tag);
    memcpy(packet + 24, tag, packet[23]);
    return 24 + packet[23];
  }
};
} // namespace handheld
