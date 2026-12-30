#include "PhoneClock.h"
#include <assert.h>
using namespace handheld;
int main() {
  PhoneClock<1024> clock;
  assert(!clock.now(42) && clock.age(42) == UINT32_MAX && !clock.sync(0, 42));
  constexpr uint32_t utc = 1800000000;
  assert(clock.sync(utc, 0xfffffe00u));
  assert(clock.now(0x1ff) == utc && clock.now(0x200) == utc + 1);
  assert(uint32_t(clock.milliseconds(0x200) -
                  clock.milliseconds(0xfffffe00u)) == 1000);
  clock.tick(0x200);
  assert(clock.now(0x201) == utc + 1);
  for (unsigned i = 1; i <= 12; i++) {
    uint32_t raw = 0x200u + i * 0x40000000u;
    clock.tick(raw);
    assert(clock.age(raw) == 1 + i * 1048576u);
    assert(clock.now(raw) == utc + 1 + i * 1048576u);
  }
  assert(clock.sync(utc - 60, 0x201));
  assert(clock.now(0x201) == utc - 60 && clock.age(0x201) == 0);
  assert(!clock.sync(0, 0x202) && clock.now(0x202) == utc - 60);
  assert(clock.sync(UINT32_MAX - 1, 0x203));
  assert(clock.now(0x603) == UINT32_MAX && clock.now(0xa03) == 0);
  PhoneClock<1024> cold;
  assert(cold.now(0xffffffffu) == 0);
  cold.tick(0xfffffff0u);
  cold.tick(0x1000u);
  assert(!cold.now(0x1000u));
}
