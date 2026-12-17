#pragma once

#include <stdint.h>

constexpr uint8_t LOW = 0;
constexpr uint8_t INPUT = 0;
constexpr uint8_t OUTPUT = 1;
enum adc_attenuation_t { ADC_6db, ADC_11db };

void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
void analogSetPinAttenuation(uint8_t pin, adc_attenuation_t attenuation);
uint32_t analogReadMilliVolts(uint8_t pin);
uint32_t millis();
