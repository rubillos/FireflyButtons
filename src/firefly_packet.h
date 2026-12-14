#pragma once

#include <stddef.h>
#include <stdint.h>

namespace firefly {

constexpr size_t packet_length = 11;
constexpr uint8_t button_message_type = 0xFA;
constexpr uint8_t status_message_type = 0xA5;
constexpr uint8_t button_masks[] = {0x01, 0x10, 0x02, 0x20, 0x04, 0x40, 0x08, 0x80};

// User-provided keypad button numbers, using the captured RF mask order.
constexpr uint8_t button_1_id = button_masks[0];
constexpr uint8_t button_2_id = button_masks[1];
constexpr uint8_t button_3_id = button_masks[2];
constexpr uint8_t button_4_id = button_masks[3];
constexpr uint8_t button_5_id = button_masks[4];
constexpr uint8_t button_6_id = button_masks[5];
constexpr uint8_t button_7_id = button_masks[6];
constexpr uint8_t button_8_id = button_masks[7];

struct Packet {
    uint32_t panel_id;
    uint8_t message_type;
    uint8_t data[4];
};

// Tentative A5 battery interpretation shared by serial and OLED: the last two
// payload bytes represent millivolts in little-endian order.
inline uint16_t candidateBatteryMillivolts(const Packet &packet) {
    return packet.data[2] | (static_cast<uint16_t>(packet.data[3]) << 8);
}

inline uint16_t calculateCrc(const uint8_t *bytes, size_t length) {
    uint16_t checksum = 0xFFFF;
    for (size_t index = 0; index < length; ++index) {
        checksum ^= static_cast<uint16_t>(bytes[index]) << 8;
        for (uint8_t bit_index = 0; bit_index < 8; ++bit_index) {
            checksum = static_cast<uint16_t>((checksum << 1) ^
                                           ((checksum & 0x8000) ? 0x8005 : 0));
        }
    }
    return checksum;
}

inline bool decodePacket(const uint8_t *bytes, size_t length, Packet &packet) {
    if (length != packet_length || bytes[0] != 0x0A) {
        return false;
    }
    const uint16_t received_crc = (static_cast<uint16_t>(bytes[9]) << 8) | bytes[10];
    if (calculateCrc(bytes, 9) != received_crc) {
        return false;
    }
    packet.panel_id = (static_cast<uint32_t>(bytes[1]) << 16) |
                      (static_cast<uint32_t>(bytes[2]) << 8) | bytes[3];
    packet.message_type = bytes[4];
    for (size_t index = 0; index < 4; ++index) {
        packet.data[index] = bytes[5 + index];
    }
    return true;
}

}  // namespace firefly
