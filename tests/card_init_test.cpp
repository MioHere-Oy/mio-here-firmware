#include "card_stubs/Arduino.h"
#include <assert.h>
extern const uint32_t g_ADigitalPinMap[];
void initVariant();
struct GpioCall {uint32_t pin,value;};
static GpioCall modes[4],writes[4];
static unsigned modeCount=0,writeCount=0;
void pinMode(uint32_t pin,uint32_t mode) {assert(modeCount<4);modes[modeCount++]={pin,mode};}
void digitalWrite(uint32_t pin,uint32_t value) {assert(writeCount<4);writes[writeCount++]={pin,value};}
void ledOff(uint32_t pin) {digitalWrite(pin,!LED_STATE_ON);}
int main() {
 initVariant();
 // Execute the actual board initialization against GPIO spies: removed controls
 // must never be scanned/driven; the buzzer transistor and active-high LEDs stay off.
 assert(modeCount==3 && writeCount==3);
 const unsigned removedPins[]={4,26,28,30,31,9};
 for(unsigned i=0;i<modeCount;i++) {
   const auto entry=modes[i];
   assert(entry.value==OUTPUT);
   assert(entry.pin==33 || entry.pin==35 || entry.pin==36);
   for(unsigned removed: removedPins) assert(entry.pin!=removed);
 }
 for(unsigned i=0;i<writeCount;i++) {assert(writes[i].value==LOW);assert(writes[i].pin==modes[i].pin);for(unsigned j=0;j<i;j++)assert(writes[i].pin!=writes[j].pin);}
 assert(writes[0].pin==33); // BEE_EN is made inactive before LED setup.
 for(unsigned i=0;i<48;i++) assert(g_ADigitalPinMap[i]==i);
 // Internal LoRa SPI must not alias the removed joystick's external SC/P0.26.
 assert(P_LORA_NSS!=26 && PIN_SPI_SCK!=3 && PIN_SPI_MOSI!=30 && PIN_SPI_MISO!=29);
}
