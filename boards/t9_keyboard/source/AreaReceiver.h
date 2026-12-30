#pragma once
#include "AreaFix.h"
#include <Arduino.h>
namespace handheld {
// T9 V1.0: Q5 drives Q3 via IO2. UART2_RX is connected to U3 TXD.
class AreaReceiver {
  static constexpr unsigned power = 34;
  bool running = false;
  void stop() {
    if (!running)
      return;
    digitalWrite(power, LOW);
    Serial1.end();
    pinMode(PIN_SERIAL1_TX, INPUT);
    pinMode(PIN_SERIAL1_RX, INPUT);
    running = false;
  }

public:
  AreaFix fix;
  void cancel() {
    stop();
    fix.cancel();
  }
  void begin(uint8_t level, uint32_t now) {
    static_assert(PIN_SERIAL1_RX == 15 && PIN_SERIAL1_TX == 16,
                  "Check T9 GPS UART");
    cancel();
    fix.begin(level, now);
    if (fix.state != AreaFix::Seeking)
      return;
    pinMode(power, OUTPUT);
    digitalWrite(power, HIGH);
    Serial1.begin(9600);
    running = true;
  }
  void poll(uint32_t now) {
    if (fix.expire(now)) {
      stop();
      return;
    }
    for (unsigned i = 0; running && i < 96 && Serial1.available(); ++i) {
      fix.read(char(Serial1.read()), now);
      if (fix.state != AreaFix::Seeking)
        stop();
    }
  }
};
} // namespace handheld
