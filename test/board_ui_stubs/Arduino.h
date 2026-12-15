#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr uint8_t LOW = 0;
constexpr uint8_t HIGH = 1;
constexpr uint8_t OUTPUT = 1;

void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
uint32_t millis();
void delay(uint32_t duration_ms);
bool ledcAttachChannel(uint8_t pin, uint32_t frequency, uint8_t resolution, uint8_t channel);
bool ledcWrite(uint8_t pin, uint32_t duty);
bool ledcDetach(uint8_t pin);
uint32_t ledcRead(uint8_t pin);
uint32_t ledcReadFreq(uint8_t pin);

struct FakeSerial {
    size_t printf(const char *format, ...);
    size_t println(const char *message = "");
};
extern FakeSerial Serial;
