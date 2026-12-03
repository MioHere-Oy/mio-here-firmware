#pragma once
#include <stdint.h>
#include "../../boards/miohere_card/arduino/variant.h"
#define OUTPUT 1
#define LOW 0
void pinMode(uint32_t pin,uint32_t mode);
void digitalWrite(uint32_t pin,uint32_t value);
void ledOff(uint32_t pin);
