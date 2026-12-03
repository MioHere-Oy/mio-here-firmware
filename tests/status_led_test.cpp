#include "../firmware/common/MioHereStatusLed.h"
#include <assert.h>
int main() {
  for (uint32_t t=0;t<10000;t++) {
    assert(miohereStatusLedOn(t,true,true,false)==((t%2000)<100));
    assert(!miohereStatusLedOn(t,true,true,true));
    assert(!miohereStatusLedOn(t,false,true,false));
    assert(!miohereStatusLedOn(t,true,false,false));
    const bool doublePulse = (t%2000)<100 || ((t%2000)>=200 && (t%2000)<300);
    assert(miohereStatusLedOn(t,true,true,false,true)==doublePulse);
    assert(miohereStatusLedOn(t,true,false,true,true)==doublePulse);
    assert(miohereStatusLedOn(t,false,false,false,true)==doublePulse);
  }
  assert(!miohereStatusLedOn(0xffffffffu,true,true,false));
  assert(miohereStatusLedOn(0,true,true,false));
  assert(!miohereStatusLedOn(0xffffffffu,true,true,true,true));
  assert(miohereStatusLedOn(0,true,false,true,true));
}
