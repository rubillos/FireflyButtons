// Native capture regression: feed 22-digit post-sync packet hex strings on stdin.
// clang++ -std=c++17 -Isrc test/check_packet_decoder.cpp -o /tmp/check_firefly_packets
#include <assert.h>
#include <iostream>
#include <string>
#include "firefly_packet.h"
#include "panel_button_map.h"

int main() {
    std::string encoded;
    size_t checked = 0;
    while (std::cin >> encoded) {
        assert(encoded.size() == firefly::packet_length * 2);
        uint8_t bytes[firefly::packet_length];
        for (size_t index = 0; index < sizeof(bytes); ++index) {
            bytes[index] = static_cast<uint8_t>(std::stoul(encoded.substr(index * 2, 2), nullptr, 16));
        }
        firefly::Packet packet;
        assert(firefly::decodePacket(bytes, sizeof(bytes), packet));
        assert(packet.panel_id == 0xEAF97F || packet.panel_id == 0xEAF958);
        assert(packet.message_type == 0xFA || packet.message_type == 0xA5);
        assert(!firefly::decodePacket(bytes, sizeof(bytes) - 1, packet));
        assert(!firefly::decodePacket(bytes, sizeof(bytes) + 1, packet));
        // Every individual bit flip must be rejected, including payload/CRC bits.
        for (size_t index = 0; index < sizeof(bytes); ++index) {
            for (uint8_t bit_index = 0; bit_index < 8; ++bit_index) {
                bytes[index] ^= 1U << bit_index;
                assert(!firefly::decodePacket(bytes, sizeof(bytes), packet));
                bytes[index] ^= 1U << bit_index;
            }
        }
        ++checked;
    }
    assert(checked > 0);
    const uint8_t hold_message[] = {0x0A, 0xEA, 0xF9, 0x7F, 0xFA, 0x01, 0x01, 0x00, 0x00, 0x2E, 0xDB};
    firefly::Packet held;
    assert(firefly::decodePacket(hold_message, sizeof(hold_message), held));
    assert(held.panel_id == 0xEAF97F && held.message_type == 0xFA);
    assert(held.data[0] == 1 && held.data[1] == 1 && held.data[2] == 0 && held.data[3] == 0);
    assert(std::string(firefly::panelName(held.panel_id)) == "KITCHEN");
    assert(std::string(firefly::panelName(0xEAF958)) == "SOFA");
    assert(std::string(firefly::panelName(0x123456)) == "UNKNOWN");
    std::cout << "Verified " << checked << " captured packets, length checks, bit-flip rejection, and hold fields.\n";
}
