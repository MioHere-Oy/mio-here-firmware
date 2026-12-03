#pragma once

#define VARIANT_MCK (64000000ul)
#define USE_LFXO
#include "WVariant.h"

#define PINS_COUNT 48
#define NUM_DIGITAL_PINS 48
#define NUM_ANALOG_INPUTS 6
#define NUM_ANALOG_OUTPUTS 0

#define PIN_LED1 35
#define PIN_LED2 36
#define LED_BUILTIN PIN_LED1
#define LED_CONN PIN_LED2
#define LED_GREEN PIN_LED1
#define LED_BLUE PIN_LED2
#define LED_STATE_ON 1

#define PIN_SERIAL1_RX 15
#define PIN_SERIAL1_TX 16

#define PIN_WIRE_SDA 13
#define PIN_WIRE_SCL 14
#define WIRE_INTERFACES_COUNT 1

#include <MioHereGat562RadioPins.h>
#define PIN_SPI_SCK GAT562_LORA_SCK
#define PIN_SPI_MOSI GAT562_LORA_MOSI
#define PIN_SPI_MISO GAT562_LORA_MISO
#define SPI_INTERFACES_COUNT 1

#define PIN_A0 5
#define PIN_A1 4
#define PIN_A2 28
#define PIN_A3 29
#define PIN_A4 30
#define PIN_A5 31
#define PIN_A6 0xff
#define PIN_A7 0xff
#define PIN_AREF 2
#define ADC_RESOLUTION 14
#define PIN_VBAT_READ PIN_A0
// Pod V1.2: USER is module pad 28 / P0.09, not GPIO28. Not used as a button.
#define MIOHERE_CARD_USER_KEY 9
// Buzzer removed: keep its transistor drive inactive, never enable PWM.
#define MIOHERE_CARD_DISABLED_BEE_EN 33

#ifdef __cplusplus
static const uint8_t SS = P_LORA_NSS;
static const uint8_t MOSI = PIN_SPI_MOSI;
static const uint8_t MISO = PIN_SPI_MISO;
static const uint8_t SCK = PIN_SPI_SCK;
static const uint8_t A0 = PIN_A0;
static const uint8_t A1 = PIN_A1;
static const uint8_t A2 = PIN_A2;
static const uint8_t A3 = PIN_A3;
static const uint8_t A4 = PIN_A4;
static const uint8_t A5 = PIN_A5;
static const uint8_t A6 = PIN_A6;
static const uint8_t A7 = PIN_A7;
static const uint8_t AREF = PIN_AREF;
#endif
