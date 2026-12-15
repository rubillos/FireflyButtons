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
    assert(std::memchr(text.packet_age, '\0', sizeof(text.packet_age)) != nullptr);
    for (const auto &line : text.lines) {
        assert(std::memchr(line, '\0', sizeof(line)) != nullptr);
        assert(std::strlen(line) <= 21);
    }
}

std::string packetAgeLabel(const firefly::PacketReceptionAge &age) {
    char label[24];
    age.format(label, sizeof(label));
    assert(std::memchr(label, '\0', sizeof(label)) != nullptr);
    return label;
}

void checkPacketReceptionAge() {
    firefly::PacketReceptionAge age;
    assert(packetAgeLabel(age).empty());
    age.update(123000);
    assert(packetAgeLabel(age).empty());
    age.onPacket(200000);
    assert(packetAgeLabel(age) == "0s");
    age.update(200999);
    assert(packetAgeLabel(age) == "0s");
    age.update(201000);
    assert(packetAgeLabel(age) == "1s");
    age.update(201999);
    assert(packetAgeLabel(age) == "1s");
    age.update(202000);
    assert(packetAgeLabel(age) == "2s");

    // Every received frame resets the whole duration, including its fraction.
    age.onPacket(202150);
    age.update(203149);
    assert(packetAgeLabel(age) == "0s");
    age.update(203150);
    assert(packetAgeLabel(age) == "1s");
    age.onPacket(203180);
    age.update(203999);
    assert(packetAgeLabel(age) == "0s");
    age.onPacket(204000);  // A repeat received while already showing zero.
    age.update(204999);
    assert(packetAgeLabel(age) == "0s");
    age.update(205000);
    assert(packetAgeLabel(age) == "1s");

    firefly::PacketReceptionAge from_boot;
    from_boot.onPacket(0);  // Zero is a valid reception time, not "unseen".
    from_boot.update(1000);
    assert(packetAgeLabel(from_boot) == "1s");

    firefly::PacketReceptionAge rollover;
    rollover.onPacket(UINT32_MAX - 500);
    rollover.update(499);
    assert(packetAgeLabel(rollover) == "1s");
    rollover.update(1499);
    assert(packetAgeLabel(rollover) == "2s");

    // Polling regularly across successive 32-bit wraps retains total elapsed
    // time rather than resetting after approximately 49.7 days.
    firefly::PacketReceptionAge long_gap;
    long_gap.onPacket(0);
    long_gap.update(UINT32_MAX);
    assert(packetAgeLabel(long_gap) == "4294967s");
    long_gap.update(0);
    long_gap.update(UINT32_MAX);
    assert(packetAgeLabel(long_gap) == "8589934s");
    long_gap.update(0);
    assert(packetAgeLabel(long_gap) == "8589934s");

    firefly::PacketReceptionAge expanding_label;
    expanding_label.onPacket(0);
    expanding_label.update(99999000);
    assert(packetAgeLabel(expanding_label) == "99999s");
    expanding_label.update(100000000);
    assert(packetAgeLabel(expanding_label) == "100000s");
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
    assert(text.find("Button:") == std::string::npos);
    assert(std::string(invalid.lines[3]).empty());
    assert(std::string(invalid.lines[4]).empty());
    assert(flatten(firefly::receiverDisplayText(true)).find("Listening...") != std::string::npos);
    assert(flatten(firefly::receiverDisplayText(false)).find("offline") != std::string::npos);
    const auto listening = firefly::receiverDisplayText(true);
    const auto offline = firefly::receiverDisplayText(false);
    assert(std::string(listening.lines[2]) == "Listening...");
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
            assert(std::string(display.lines[4]) == "Button: " + std::to_string(button_index + 1));
            assert(std::string(display.lines[5]) == event_names[event_index]);
        }
    }
    firefly::Packet simultaneous{0x001234, firefly::button_message_type, {0xFF, 0x01, 0x10, 0x02}};
    auto display = firefly::packetDisplayText(&simultaneous, -82.5f);
    checkBounds(display);
    assert(std::string(display.lines[3]) == "TX: 001234");
    assert(std::string(display.lines[4]) == "Button: 1-8");
    assert(std::string(display.lines[5]) == "PRESS HOLD SREL LREL");

    firefly::Packet empty{0xEAF97F, firefly::button_message_type, {0, 0, 0, 0}};
    display = firefly::packetDisplayText(&empty, -82.5f);
    checkBounds(display);
    assert(std::string(display.lines[3]) == "TX: EAF97F (KITCHEN)");
    assert(std::string(display.lines[4]) == "Button: none");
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
    assert(std::string(display.lines[5]) == "Battery: 65.535V");
    assert(text.find("FF FF FF FF") == std::string::npos);
    assert(text.find("Button:") == std::string::npos);

    packet = {0xEAF97F, firefly::status_message_type, {0x00, 0x80, 0x0C, 0x0C}};
    display = firefly::packetDisplayText(&packet, -82.5f);
    text = flatten(display);
    assert(std::string(display.lines[3]) == "TX: EAF97F (KITCHEN)");
    assert(std::string(display.lines[4]) == "STATUS (A5)");
    assert(std::string(display.lines[5]) == "Battery: 3.084V");
    assert(text.find("00 80 0C 0C") == std::string::npos);

    packet = {0xEAF958, firefly::status_message_type, {0x00, 0x80, 0xC3, 0x0B}};
    display = firefly::packetDisplayText(&packet, -82.5f);
    text = flatten(display);
    assert(std::string(display.lines[3]) == "TX: EAF958 (SOFA)");
    assert(std::string(display.lines[4]) == "STATUS (A5)");
    assert(std::string(display.lines[5]) == "Battery: 3.011V");
    assert(text.find("00 80 C3 0B") == std::string::npos);
    assert(text.find("Button:") == std::string::npos);

    packet.message_type = 0x42;
    display = firefly::packetDisplayText(&packet, -82.5f);
    text = flatten(display);
    assert(std::string(display.lines[4]) == "TYPE: 42");
    assert(std::string(display.lines[5]) == "00 80 C3 0B");
    assert(text.find("Battery:") == std::string::npos);
    assert(text.find("INVALID") == std::string::npos);
    assert(text.find("Button:") == std::string::npos);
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
            assert(text.find("Button:") != std::string::npos);
        } else {
            assert(text.find("Button:") == std::string::npos);
        }
        ++checked;
    }
    std::cout << "OLED capture replay: " << checked << " CRC-valid packets.\n";
}
}  // namespace

int main() {
    checkPacketReceptionAge();
    checkInvalidAndReceiverState();
    checkButtonNumbersAndEvents();
    checkRssiStatus();
    checkOtherValidMessageTypes();
    replayCapturedPackets();
    std::cout << "OLED IDs/panel names, all eight button numbers/events, bounds, and invalid/status filtering passed.\n";
}
