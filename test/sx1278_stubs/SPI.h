#pragma once

#include <stdint.h>

constexpr uint8_t MSBFIRST = 1;
constexpr uint8_t SPI_MODE0 = 0;

class SPISettings {
public:
    SPISettings(uint32_t, uint8_t, uint8_t) {}
};

class SPIClass {
public:
    void begin(uint8_t, uint8_t, uint8_t, uint8_t) {}
    void beginTransaction(const SPISettings &);
    uint8_t transfer(uint8_t value);
    void endTransaction() {}
private:
    bool expecting_address = true;
    bool writing = false;
    uint8_t address = 0;
};

extern SPIClass SPI;
