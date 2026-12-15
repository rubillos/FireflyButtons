#pragma once

#include <Arduino.h>
#include "pins.h"
#include "radio_packet.h"

struct Sx1278Failure {
    const char *reason = "none";
    uint8_t address = 0;
    uint8_t expected = 0;
    uint8_t actual = 0;
    uint8_t mask = 0xFF;
};

// Receive-only FSK driver for the low-band Heltec and LILYGO SX1278 radios.
class Sx1278Receiver {
public:
    bool begin();
    ReceiveResult poll(RadioPacket &packet);
    uint8_t version() const { return chip_version; }
    const Sx1278Failure &failure() const { return last_failure; }

private:
    enum class OperatingMode : uint8_t { sleep = 0, standby = 1, receive = 5 };
    uint8_t readRegister(uint8_t address);
    void writeRegister(uint8_t address, uint8_t value);
    bool writeChecked(uint8_t address, uint8_t value, uint8_t mask = 0xFF);
    bool fail(const char *reason, uint8_t address, uint8_t expected, uint8_t actual,
              uint8_t mask = 0xFF);
    bool setMode(OperatingMode mode);
    bool restartReceive();
    uint8_t chip_version = 0;
    bool receiving_packet = false;
    uint32_t packet_started_ms = 0;
    float packet_rssi_dbm = 0;
    Sx1278Failure last_failure;
};
