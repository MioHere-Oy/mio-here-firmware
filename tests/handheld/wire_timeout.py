"""Exercise the generated Wire master methods with stalled TWIM events."""

from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
driver = root / ".build/miohere-pairing/miohere_t9_keyboard/Wire_nRF52.cpp"
source = driver.read_text(encoding="utf8")
methods = []
for signature in (
    "requestFrom(uint8_t address, size_t quantity, bool stopBit)",
    "endTransmission(bool stopBit)",
):
    start = source.index("uint8_t TwoWire::" + signature)
    end = source.index("\n}", start) + 2
    methods.append(source[start:end])
stub = r"""
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
constexpr uint32_t TWIM_ERRORSRC_ANACK_Msk=2,TWIM_ERRORSRC_DNACK_Msk=4;
struct Twim {
  struct {uint32_t PTR=0,MAXCNT=0,AMOUNT=1;} RXD,TXD;
  uint32_t ADDRESS=0,ERRORSRC=0,EVENTS_ERROR=0;
  uint32_t EVENTS_RXSTARTED=1,EVENTS_LASTRX=1,EVENTS_TXSTARTED=1,EVENTS_LASTTX=1;
  uint32_t EVENTS_STOPPED=0,EVENTS_SUSPENDED=1;
  uint32_t TASKS_RESUME=0,TASKS_STARTRX=0,TASKS_STARTTX=0,TASKS_SUSPEND=0,TASKS_STOP=0;
};
struct TwoWire {
  Twim regs;
  Twim *_p_twim=&regs;
  uint8_t txAddress=52; bool transmissionBegun=true;
  unsigned ticks=0,stops=0,starts=0;
  struct Buffer {
    uint32_t _aucBuffer=0,_iHead=0;
    void clear(){_iHead=0;}
    int available(){return 1;}
  } rxBuffer,txBuffer;
  uint32_t micros(){
    assert(++ticks<=17);
    return 0xfffff000u + ticks*1000u;
  }
  void end(){++stops;}
  void begin(){++starts;}
  uint8_t requestFrom(uint8_t,size_t,bool);
  uint8_t endTransmission(bool);
};
"""
cases = r"""
int main(){
  for(int write=0;write<2;++write){
    for(int stall=0;stall<4;++stall){
      TwoWire wire;
      auto &r=wire.regs;
      if(stall==0)r.EVENTS_TXSTARTED=r.EVENTS_RXSTARTED=0;
      if(stall==1)r.EVENTS_LASTRX=r.EVENTS_LASTTX=0;
      if(stall==3)r.EVENTS_SUSPENDED=0;
      if(write)assert(wire.endTransmission(stall!=3)==4);
      else assert(wire.requestFrom(52,1,stall!=3)==0);
      assert(wire.stops==1&&wire.starts==1&&wire.ticks==16);
      assert(!r.EVENTS_RXSTARTED&&!r.EVENTS_LASTRX&&!r.EVENTS_TXSTARTED&&!r.EVENTS_LASTTX);
      wire.ticks=0;
      r.EVENTS_TXSTARTED=r.EVENTS_LASTTX=r.EVENTS_RXSTARTED=r.EVENTS_LASTRX=r.EVENTS_SUSPENDED=1;
      if(write)assert(wire.endTransmission(false)==0);
      else assert(wire.requestFrom(52,1,false)==1);
      assert(wire.ticks==1&&wire.starts==1);
    }
  }
}
"""
with tempfile.TemporaryDirectory() as folder:
    src = Path(folder) / "wire.cpp"
    exe = Path(folder) / "wire.exe"
    src.write_text(stub + "\n".join(methods) + cases, encoding="utf8")
    subprocess.run(["clang++", "-std=c++17", str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], timeout=5, check=True)
print("Eight Wire stalls including timer wrap and subsequent transfer passed.")
