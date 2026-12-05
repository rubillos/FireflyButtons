#pragma once

#include <Arduino.h>
#include "firefly_packet.h"

// Initial estimate from SDR captures; assumes the module has a 26 MHz crystal.
#ifndef FIREFLY_FREQUENCY_HZ
#define FIREFLY_FREQUENCY_HZ 430995000UL
#endif

struct RadioPacket {
    uint8_t bytes[firefly::packet_length];
    float rssi_dbm;
    uint8_t link_quality;
};

enum class ReceiveResult { none, packet, recovered, error };

class Cc1101Receiver {
public:
    bool begin();
    ReceiveResult poll(RadioPacket &packet);
    uint8_t version() const { return chip_version; }

private:
    bool select();
    void deselect();
    bool strobe(uint8_t command);
    bool writeRegister(uint8_t address, uint8_t value);
    bool readRegister(uint8_t address, uint8_t &value, bool status = false);
    bool restartReceive();
    uint8_t chip_version = 0;
    uint32_t packet_started_ms = 0;
    bool receiving_packet = false;
};
