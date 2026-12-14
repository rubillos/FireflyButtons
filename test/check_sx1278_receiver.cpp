// Compile the actual SPI driver against a simulated radio to check bounded
// failure paths, packet/FIFO handling, and that no operation selects TX mode.
#include <SPI.h>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>
#include "sx1278_receiver.h"

namespace {
struct FakeRadio {
    std::array<uint8_t, 128> registers{};
    std::deque<uint8_t> fifo;
    std::vector<uint8_t> selected_modes;
    uint32_t time_us = 0;
    bool disconnected = false;
    bool mode_ready = true;
    bool pll_locked = true;
    bool calibration_stuck = false;
    bool fifo_flush_stuck = false;
    bool rx_mode_bit_stale = true;
    // These fields read as device feedback/reserved bits rather than echoing
    // the entire value written by the host.
    uint8_t lna_gain_feedback = 0x80;  // G4, even when the host requests G1.
    uint8_t osc_unused_bits = 0x10;
    uint8_t bitrate_unused_bits = 0xA0;
    int readback_fault = -1;

    FakeRadio() {
        registers[0x42] = 0x12;
        registers[0x3E] = 0x80;
        registers[0x3F] = 0x40;
    }

    uint8_t read(uint8_t address) {
        if (disconnected) return 0xFF;
        if (address == 0x00) {
            if (fifo.empty()) return 0;
            const uint8_t value = fifo.front();
            fifo.pop_front();
            if (fifo.empty()) registers[0x3F] &= ~0x04;
            return value;
        }
        uint8_t value = registers[address];
        if (address == 0x01 && (value & 7) == 5 && rx_mode_bit_stale) {
            value &= ~0x01;  // Observed SX127x FSK RX-mode readback quirk.
        }
        if (address == 0x0C) value = (value & 0x1F) | lna_gain_feedback;
        if (address == 0x24) value = (value & 0x0F) | osc_unused_bits;
        if (address == 0x5D) value = (value & 0x0F) | bitrate_unused_bits;
        if (address == 0x3E && !mode_ready) value &= ~0x80;
        if (address == 0x3E && !pll_locked) value &= ~0x10;
        if (address == 0x3F) {
            value = (value & ~0x40) | (fifo.empty() ? 0x40 : 0);
        }
        if (address == readback_fault) value ^= 1;
        return value;
    }

    void write(uint8_t address, uint8_t value) {
        if (disconnected) return;
        if (address == 0x01) {
            selected_modes.push_back(value & 7);
            assert((value & 7) != 2 && (value & 7) != 3);
            // Live Heltec idle RX reported 0x18: PLL locked and RSSI active,
            // without ModeReady/RxReady. Preamble-triggered AGC need not have
            // completed just because RX mode was requested.
            registers[0x3E] = (value & 7) == 5 ? 0x18 : 0x80;
        }
        if (address == 0x3F && (value & 0x10)) {
            if (fifo_flush_stuck) return;
            fifo.clear();
            registers[0x3F] = 0x40;
            return;
        }
        if (address == 0x3B) {
            // Preserve a read-only temperature-change flag in both writes.
            registers[address] = (value & 0x87) | 0x08;
            if ((value & 0x40) && calibration_stuck) registers[address] |= 0x20;
            return;
        }
        registers[address] = value;
    }

    void receive(const std::vector<uint8_t> &bytes, bool complete = true) {
        fifo.assign(bytes.begin(), bytes.end());
        registers[0x3E] = 0x19;  // Sync match; do not invent ready flags.
        registers[0x3F] = complete ? 0x04 : 0x00;
        registers[0x11] = 164;  // -82 dBm
    }
};
FakeRadio radio;

void expectFailure(const Sx1278Receiver &receiver, const char *reason,
                   uint8_t address, uint8_t expected, uint8_t actual, uint8_t mask) {
    const auto &failure = receiver.failure();
    assert(failure.reason && std::strcmp(failure.reason, reason) == 0);
    assert(failure.address == address);
    assert(failure.expected == expected);
    assert(failure.actual == actual);
    assert(failure.mask == mask);
}
}  // namespace

SPIClass SPI;
void SPIClass::beginTransaction(const SPISettings &) { expecting_address = true; }
uint8_t SPIClass::transfer(uint8_t value) {
    if (expecting_address) {
        expecting_address = false;
        writing = value & 0x80;
        address = value & 0x7F;
        return 0;
    }
    if (writing) { radio.write(address, value); return 0; }
    return radio.read(address);
}
void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t, uint8_t) {}
uint32_t millis() { return radio.time_us / 1000; }
uint32_t micros() { radio.time_us += 100; return radio.time_us; }
void delay(uint32_t duration_ms) { radio.time_us += duration_ms * 1000; }
void delayMicroseconds(uint32_t duration_us) { radio.time_us += duration_us; }

int main() {
    Sx1278Receiver receiver;
    assert(receiver.begin());
    assert(std::strcmp(receiver.failure().reason, "none") == 0);
    assert(receiver.version() == 0x12);
    assert(radio.registers[0x01] == 0x0D);
    assert(radio.read(0x01) == 0x0C && radio.read(0x3E) == 0x18);
    assert(radio.read(0x0C) == 0x80);  // Live AGC gain need not echo G1.
    assert(radio.read(0x24) == 0x17 && radio.read(0x5D) == 0xA3);
    assert(radio.registers[0x27] == 0x11 && radio.registers[0x28] == 0x2D &&
           radio.registers[0x29] == 0xD4);
    assert(radio.registers[0x30] == 0 && radio.registers[0x31] == 0x40 &&
           radio.registers[0x32] == 11);
    const uint32_t frequency_word = (static_cast<uint32_t>(radio.registers[0x06]) << 16) |
                                    (radio.registers[0x07] << 8) | radio.registers[0x08];
    assert(std::abs(frequency_word * (32000000.0 / 524288) - FIREFLY_FREQUENCY_HZ) < 31);
    assert(radio.registers[0x02] == 0x03 && radio.registers[0x03] == 0x23 &&
           radio.registers[0x5D] == 3 && radio.registers[0x12] == 2);

    RadioPacket packet{};
    assert(receiver.poll(packet) == ReceiveResult::none);
    for (unsigned poll_index = 0; poll_index < 100; ++poll_index) {
        radio.time_us += 1000;
        assert(receiver.poll(packet) == ReceiveResult::none);
    }
    assert(radio.read(0x3E) == 0x18);  // A quiet channel remains initialized.
    const std::vector<uint8_t> message = {0x0A, 0xEA, 0xF9, 0x58, 0xFA, 0x02, 0, 0, 0, 0x7A, 0xEB};
    radio.receive(message);
    assert(receiver.poll(packet) == ReceiveResult::packet);
    assert(std::equal(message.begin(), message.end(), packet.bytes));
    assert(packet.rssi_dbm == -82 && !packet.has_link_quality);
    firefly::Packet decoded;
    assert(firefly::decodePacket(packet.bytes, sizeof(packet.bytes), decoded));
    assert(decoded.panel_id == 0xEAF958 && decoded.data[0] == 2);
    assert(radio.fifo.empty() && radio.registers[0x01] == 0x0D);
    assert(receiver.poll(packet) == ReceiveResult::none);

    // A definite mode mismatch must still fail, without treating missing
    // ModeReady/RxReady flags during ordinary idle RX as a radio failure.
    radio.write(0x01, 0x09);
    assert(receiver.poll(packet) == ReceiveResult::error);
    expectFailure(receiver, "receive mode", 0x01, 0x0D, 0x09, 0xFE);
    assert(receiver.begin());
    assert(std::strcmp(receiver.failure().reason, "none") == 0);

    radio.receive({0x0A, 0xEA}, false);
    assert(receiver.poll(packet) == ReceiveResult::none);
    radio.time_us += 21000;
    assert(receiver.poll(packet) == ReceiveResult::recovered);
    assert(radio.fifo.empty());
    radio.receive({0x0A, 0xEA});  // Premature PayloadReady cannot read stale padding.
    assert(receiver.poll(packet) == ReceiveResult::recovered);
    radio.receive(message);
    radio.registers[0x3F] |= 0x10;
    assert(receiver.poll(packet) == ReceiveResult::recovered);
    assert(radio.fifo.empty());

    radio.disconnected = true;
    assert(receiver.poll(packet) == ReceiveResult::error);
    radio = FakeRadio{};
    radio.registers[0x42] = 0;
    assert(!receiver.begin());
    expectFailure(receiver, "chip version", 0x42, 0x12, 0x00, 0xFF);
    radio = FakeRadio{};
    radio.readback_fault = 0x28;
    assert(!receiver.begin());
    expectFailure(receiver, "register readback", 0x28, 0x2D, 0x2C, 0xFF);
    radio = FakeRadio{};
    radio.readback_fault = 0x0C;  // Stable LNA boost/config bits remain checked.
    assert(!receiver.begin());
    expectFailure(receiver, "register readback", 0x0C, 0x20, 0x81, 0x1B);
    radio = FakeRadio{};
    radio.mode_ready = false;
    assert(!receiver.begin());
    expectFailure(receiver, "mode-ready timeout", 0x3E, 0x80, 0x00, 0x80);
    assert(radio.time_us < 30000);
    radio = FakeRadio{};
    radio.pll_locked = false;
    assert(!receiver.begin());
    expectFailure(receiver, "mode-ready timeout", 0x3E, 0x10, 0x08, 0x10);
    assert(radio.time_us < 30000);
    radio = FakeRadio{};
    radio.fifo_flush_stuck = true;
    radio.fifo.push_back(0xAA);
    assert(!receiver.begin());
    expectFailure(receiver, "FIFO flush", 0x3F, 0x40, 0x00, 0x40);
    radio = FakeRadio{};
    radio.calibration_stuck = true;
    assert(!receiver.begin());
    expectFailure(receiver, "image calibration timeout", 0x3B, 0x00, 0x2A, 0x20);
    assert(radio.time_us < 50000);
    radio = FakeRadio{};
    assert(receiver.begin());
    assert(std::strcmp(receiver.failure().reason, "none") == 0);  // Retry clears the old error.
    assert(receiver.poll(packet) == ReceiveResult::none);
    std::puts("SX1278 observed idle IRQs, PLL lock, live/reserved readbacks, diagnostics, receive/recovery, bounded failures, and receive-only checks passed.");
}
