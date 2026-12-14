#pragma once

#include <stdint.h>
#include "firefly_packet.h"

struct RadioPacket {
    uint8_t bytes[firefly::packet_length];
    float rssi_dbm;
    uint8_t link_quality;
    bool has_link_quality = true;
};

enum class ReceiveResult { none, packet, recovered, error };
