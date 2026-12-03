#include <Arduino.h>
#include <SPI.h>
#include "target.h"
MioHereCardBoard board;
RADIO_CLASS radio = new Module(P_LORA_NSS,P_LORA_DIO_1,P_LORA_RESET,P_LORA_BUSY,SPI);
WRAPPER_CLASS radio_driver(radio,board);
// No RTC appears on the Card schematic; the App supplies authoritative time.
VolatileRTCClock rtc_clock;
MioHereCardSensors sensors;
void MioHereCardBoard::begin() {
 NRF52BoardDCDC::begin();
 pinMode(PIN_VBAT_READ,INPUT);
 pinMode(SX126X_POWER_EN,OUTPUT);digitalWrite(SX126X_POWER_EN,HIGH);delay(10);
}
uint16_t MioHereCardBoard::getBattMilliVolts() {
 analogReference(AR_INTERNAL_3_0);analogReadResolution(12);analogSampleTime(40);
 // Pod V1.2 R15=1M above ADC and R17=1.5M below: battery = ADC * 5/3.
 constexpr uint32_t samples=8;uint32_t sum=0;
 for(uint32_t i=0;i<samples;i++)sum+=analogRead(PIN_VBAT_READ);
 return (sum*5000+samples*2048)/(samples*4096);
}
bool radio_init() {return radio.std_init(&SPI);}
mesh::LocalIdentity radio_new_identity() {
 RadioNoiseListener rng(radio);return mesh::LocalIdentity(&rng);
}
