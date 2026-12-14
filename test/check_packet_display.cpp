// Native OLED content regression; no Arduino or display hardware is required.
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>

#include "packet_display.h"

namespace {
void checkBounds(const firefly::PacketDisplayText &text) {
    assert(std::string(text.lines[0]) == "Firefly Decoder");
    assert(std::string(text.lines[1]).empty());
    for (const auto &line : text.lines) {
        assert(std::memchr(line, '\0', sizeof(line)) != nullptr);
        assert(std::strlen(line) <= 21);
    }
}

std::string flatten(const firefly::PacketDisplayText &text) {
    checkBounds(text);
    std::string result;
    for (const auto &line : text.lines) {
        result += line;
        result += '\n';
    }
    return result;
}

void checkInvalidAndReceiverState() {
    const auto invalid = firefly::packetDisplayText(nullptr, -82.5f);
    const std::string text = flatten(invalid);
    assert(std::string(invalid.lines[2]) == "INVALID");
    assert(text.find("INVALID") != std::string::npos);
    assert(text.find("TX:") == std::string::npos);
    assert(text.find("Btn:") == std::string::npos);
    assert(std::string(invalid.lines[3]).empty());
    assert(std::string(invalid.lines[4]).empty());
    assert(flatten(firefly::receiverDisplayText(true)).find("Listening") != std::string::npos);
    assert(flatten(firefly::receiverDisplayText(false)).find("offline") != std::string::npos);
    const auto listening = firefly::receiverDisplayText(true);
    const auto offline = firefly::receiverDisplayText(false);
    assert(std::string(listening.lines[2]) == "Listening");
    assert(std::string(listening.lines[3]).empty());
    assert(std::string(offline.lines[2]) == "Receiver offline");
    assert(std::string(offline.lines[3]) == "Retrying radio...");
}

void checkButtonNumbersAndEvents() {
    constexpr const char *event_names[] = {"PRESS", "HOLD", "SHORT RELEASE", "LONG RELEASE"};
    for (size_t button_index = 0; button_index < sizeof(firefly::button_masks); ++button_index) {
        for (size_t event_index = 0; event_index < 4; ++event_index) {
            firefly::Packet packet{0xEAF958, firefly::button_message_type, {0, 0, 0, 0}};
            packet.data[event_index] = firefly::button_masks[button_index];
            // Actual held frames retain their current-press mask too.
            if (event_index == 1) packet.data[0] = packet.data[1];
            const auto display = firefly::packetDisplayText(&packet, -82.5f);
            checkBounds(display);
            assert(std::string(display.lines[2]) == "VALID: -82.5dBm");
            assert(std::string(display.lines[3]) == "TX: EAF958 (SOFA)");
            assert(std::string(display.lines[4]) == "Btn: " + std::to_string(button_index + 1));
            assert(std::string(display.lines[5]) == event_names[event_index]);
        }
    }
    firefly::Packet simultaneous{0x001234, firefly::button_message_type, {0xFF, 0x01, 0x10, 0x02}};
    auto display = firefly::packetDisplayText(&simultaneous, -82.5f);
    checkBounds(display);
    assert(std::string(display.lines[3]) == "TX: 001234");
    assert(std::string(display.lines[4]) == "Btn: 1,2,3,4,5,6,7,8");
    assert(std::string(display.lines[5]) == "PRESS HOLD SREL LREL");

    firefly::Packet empty{0xEAF97F, firefly::button_message_type, {0, 0, 0, 0}};
    display = firefly::packetDisplayText(&empty, -82.5f);
    checkBounds(display);
    assert(std::string(display.lines[3]) == "TX: EAF97F (KITCHEN)");
    assert(std::string(display.lines[4]) == "Btn: none");
    assert(std::string(display.lines[5]) == "NO BUTTON EVENT");
}

void checkRssiStatus() {
    const firefly::Packet packet{0xEAF958, firefly::button_message_type, {0x01, 0, 0, 0}};
    const auto integer_rssi = firefly::packetDisplayText(&packet, -82.0f);
    checkBounds(integer_rssi);
    assert(std::string(integer_rssi.lines[2]) == "VALID: -82.0dBm");
    const auto weak_rssi = firefly::packetDisplayText(&packet, -127.5f);
    checkBounds(weak_rssi);
    assert(std::string(weak_rssi.lines[2]) == "VALID: -127.5dBm");
}

void checkOtherValidMessageTypes() {
    // A status payload can resemble every button mask without being a button.
    firefly::Packet packet{0xABCDEF, firefly::status_message_type, {0xFF, 0xFF, 0xFF, 0xFF}};
    auto display = firefly::packetDisplayText(&packet, -82.5f);
    std::string text = flatten(display);
    assert(std::string(display.lines[3]) == "TX: ABCDEF");
    assert(std::string(display.lines[4]) == "STATUS (A5)");
    assert(std::string(display.lines[5]) == "FF FF FF FF");
    assert(text.find("Btn:") == std::string::npos);

    packet.panel_id = 0xEAF958;
    display = firefly::packetDisplayText(&packet, -82.5f);
    text = flatten(display);
    assert(std::string(display.lines[3]) == "TX: EAF958 (SOFA)");
    assert(std::string(display.lines[4]) == "STATUS (A5)");
    assert(text.find("Btn:") == std::string::npos);

    packet.message_type = 0x42;
    display = firefly::packetDisplayText(&packet, -82.5f);
    text = flatten(display);
    assert(std::string(display.lines[4]) == "TYPE: 42");
    assert(text.find("INVALID") == std::string::npos);
    assert(text.find("Btn:") == std::string::npos);
}

void replayCapturedPackets() {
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
        const auto display = firefly::packetDisplayText(&packet, -82.5f);
        const std::string text = flatten(display);
        assert(text.find("VALID: -82.5dBm") != std::string::npos);
        assert(std::string(display.lines[3]) == (packet.panel_id == 0xEAF97F ?
               "TX: EAF97F (KITCHEN)" : "TX: EAF958 (SOFA)"));
        if (packet.message_type == firefly::button_message_type) {
            assert(text.find("Btn:") != std::string::npos);
        } else {
            assert(text.find("Btn:") == std::string::npos);
        }
        ++checked;
    }
    std::cout << "OLED capture replay: " << checked << " CRC-valid packets.\n";
}
}  // namespace

int main() {
    checkInvalidAndReceiverState();
    checkButtonNumbersAndEvents();
    checkRssiStatus();
    checkOtherValidMessageTypes();
    replayCapturedPackets();
    std::cout << "OLED IDs/panel names, all eight button numbers/events, bounds, and invalid/status filtering passed.\n";
}
