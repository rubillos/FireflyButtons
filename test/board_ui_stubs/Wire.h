#pragma once

#include <stddef.h>
#include <stdint.h>

class TwoWire {
public:
    bool begin(int sda_pin, int scl_pin, uint32_t clock_hz);
    void setTimeOut(uint16_t timeout_ms);
    void beginTransmission(uint8_t address);
    size_t write(uint8_t value);
    size_t write(const uint8_t *bytes, size_t length);
    uint8_t endTransmission();
};
extern TwoWire Wire;
