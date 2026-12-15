#include "sx1278_receiver.h"

#if FIREFLY_STANDALONE_RECEIVER

#include <SPI.h>

namespace {
constexpr uint8_t fifo_register = 0x00;
constexpr uint8_t mode_register = 0x01;
constexpr uint8_t rssi_register = 0x11;
constexpr uint8_t irq_flags_1_register = 0x3E;
constexpr uint8_t irq_flags_2_register = 0x3F;
constexpr uint8_t version_register = 0x42;
constexpr uint8_t low_frequency_mode = 0x08;
constexpr uint8_t mode_ready_flag = 0x80;
constexpr uint8_t pll_lock_flag = 0x10;
// FSK RX can work while bit 0 reads its previous value (RadioLib issue #276).
constexpr uint8_t receive_mode_readback_mask = 0xFE;
constexpr uint8_t sync_match_flag = 0x01;
constexpr uint8_t fifo_empty_flag = 0x40;
constexpr uint8_t fifo_overrun_flag = 0x10;
constexpr uint8_t payload_ready_flag = 0x04;
const SPISettings spi_settings(4000000, MSBFIRST, SPI_MODE0);

struct RegisterSetting {
    uint8_t address;
    uint8_t value;
    uint8_t mask = 0xFF;
};

// Semtech SX1276/77/78/79 datasheet, FSK register map. These settings assume
// a 32 MHz radio crystal. No native CRC, whitening, or Manchester.
// Fixed mode preserves all 11 captured post-sync bytes, including 0A and CRC.
constexpr RegisterSetting settings[] = {
    {0x02, 0x03}, {0x03, 0x23}, {0x5D, 0x03, 0x0F},  // 39.841257 kbit/s
    {0x04, 0x03, 0x3F}, {0x05, 0x9E},  // 56.518555 kHz deviation
    // Gain bits 7:5 report CURRENT AGC gain, not an echo of the written gain.
    // Verify only the documented LF/HF boost configuration; bit 2 is reserved.
    {0x0C, 0x20, 0x1B},
    {0x0D, 0x0E},  // AGC on, trigger on preamble; AFC off
    {0x0E, 0x02},  // RSSI smoothing: eight samples, zero offset
    // SX127x FSK bandwidth is SINGLE-SIDED. 125 kHz here is 250 kHz total,
    // the nearest total bandwidth to the validated CC1101's 270.833 kHz.
    {0x12, 0x02, 0x1F}, {0x13, 0x02, 0x1F},
    {0x1F, 0xAA},  // Preamble detector: two AA bytes, default tolerance
    {0x20, 0x00}, {0x21, 0x00}, {0x22, 0x00},  // No idle RX timeouts
    {0x23, 0x00},  // No additional inter-packet delay
    {0x24, 0x07, 0x07},  // CLKOUT off; upper bits are read-only/trigger
    {0x27, 0x11},  // Manual RX restart, AA preamble, two-byte sync
    {0x28, 0x2D}, {0x29, 0xD4},
    {0x30, 0x00},  // Fixed packet, no DC-free coding, CRC, address filtering
    {0x31, 0x40},  // Packet mode, no io-homecontrol, length high bits zero
    {0x32, firefly::packet_length},
    {0x35, 0x0A},  // FIFO threshold at ten bytes (packet is eleven)
    {0x40, 0x00}, {0x41, 0x00, 0xF1},  // DIO0=PayloadReady
};
}  // namespace

uint8_t Sx1278Receiver::readRegister(uint8_t address) {
    SPI.beginTransaction(spi_settings);
    digitalWrite(sx1278_cs_pin, LOW);
    SPI.transfer(address & 0x7F);
    const uint8_t value = SPI.transfer(0);
    digitalWrite(sx1278_cs_pin, HIGH);
    SPI.endTransaction();
    return value;
}

void Sx1278Receiver::writeRegister(uint8_t address, uint8_t value) {
    SPI.beginTransaction(spi_settings);
    digitalWrite(sx1278_cs_pin, LOW);
    SPI.transfer(address | 0x80);
    SPI.transfer(value);
    digitalWrite(sx1278_cs_pin, HIGH);
    SPI.endTransaction();
}

bool Sx1278Receiver::fail(const char *reason, uint8_t address, uint8_t expected,
                         uint8_t actual, uint8_t mask) {
    last_failure = {reason, address, expected, actual, mask};
    return false;
}

bool Sx1278Receiver::writeChecked(uint8_t address, uint8_t value, uint8_t mask) {
    writeRegister(address, value);
    const uint8_t actual = readRegister(address);
    return (actual & mask) == (value & mask) ||
           fail("register readback", address, value, actual, mask);
}

bool Sx1278Receiver::setMode(OperatingMode mode) {
    const uint8_t requested = low_frequency_mode | static_cast<uint8_t>(mode);
    const uint8_t mask = mode == OperatingMode::receive ? receive_mode_readback_mask : 0xFF;
    // RxReady follows RSSI/AGC/AFC; our AGC waits for a preamble. An idle
    // receiver must start without a keypad transmission (observed IRQ1=0x18).
    // PLL lock is the signal-independent RX startup condition. Keep the XO's
    // ModeReady check for standby, but do not require RX readiness flags.
    const uint8_t ready_mask = mode == OperatingMode::receive ? pll_lock_flag : mode_ready_flag;
    writeRegister(mode_register, requested);
    const uint32_t started_us = micros();
    uint8_t actual = 0;
    uint8_t flags = 0;
    do {
        actual = readRegister(mode_register);
        const bool matched = (actual & mask) == (requested & mask);
        if (mode == OperatingMode::sleep && matched) return true;
        flags = readRegister(irq_flags_1_register);
        if (actual == 0xFF) {
            return fail("mode SPI read", mode_register, requested, actual, mask);
        }
        if (flags == 0xFF) {
            return fail("mode SPI read", irq_flags_1_register, ready_mask, flags, ready_mask);
        }
        if (matched && (flags & ready_mask) == ready_mask) return true;
    } while (micros() - started_us < 10000);
    if ((actual & mask) != (requested & mask)) {
        return fail("register readback", mode_register, requested, actual, mask);
    }
    return fail("mode-ready timeout", irq_flags_1_register, ready_mask, flags, ready_mask);
}

bool Sx1278Receiver::restartReceive() {
    receiving_packet = false;
    if (!setMode(OperatingMode::standby)) return false;
    // Writing FifoOverrun clears the FIFO even when it has not overrun.
    writeRegister(irq_flags_2_register, fifo_overrun_flag);
    const uint8_t flags = readRegister(irq_flags_2_register);
    if (flags == 0xFF || !(flags & fifo_empty_flag)) {
        return fail("FIFO flush", irq_flags_2_register, fifo_empty_flag, flags, fifo_empty_flag);
    }
    return setMode(OperatingMode::receive);
}

bool Sx1278Receiver::begin() {
    last_failure = {};
    pinMode(sx1278_cs_pin, OUTPUT);
    digitalWrite(sx1278_cs_pin, HIGH);
    pinMode(sx1278_dio0_pin, INPUT);
    pinMode(sx1278_reset_pin, OUTPUT);
    SPI.begin(sx1278_sck_pin, sx1278_miso_pin, sx1278_mosi_pin, sx1278_cs_pin);
    digitalWrite(sx1278_reset_pin, LOW);
    delayMicroseconds(150);
    digitalWrite(sx1278_reset_pin, HIGH);
    // Reset performs the initial low-band image calibration at 434 MHz.
    delay(10);
    chip_version = readRegister(version_register);
    if (chip_version != 0x12) {
        return fail("chip version", version_register, 0x12, chip_version);
    }
    if (!setMode(OperatingMode::sleep) || !setMode(OperatingMode::standby)) return false;
    for (const RegisterSetting &setting : settings) {
        if (!writeChecked(setting.address, setting.value, setting.mask)) return false;
    }
    // RegImageCal also contains read-only temperature/calibration flags.
    if (!writeChecked(0x3B, 0x02, 0x87)) return false;
    constexpr uint32_t frequency_word =
        (static_cast<uint64_t>(FIREFLY_FREQUENCY_HZ) * 524288 + 16000000) / 32000000;
    static_assert(FIREFLY_FREQUENCY_HZ >= 137000000UL && FIREFLY_FREQUENCY_HZ <= 525000000UL,
                  "SX1278 frequency must be within its low-band tuning range");
    for (uint8_t index = 0; index < 3; ++index) {
        const uint8_t value = (frequency_word >> (16 - 8 * index)) & 0xFF;
        if (!writeChecked(0x06 + index, value)) return false;
    }
    // Calibrate IQ/RSSI at the actual receive frequency. No transmitter modes
    // exist in this driver. Bound calibration so a failed radio cannot hang.
    writeRegister(0x3B, 0x42);
    const uint32_t calibration_started_us = micros();
    uint8_t calibration = readRegister(0x3B);
    while (calibration & 0x20) {
        if (micros() - calibration_started_us > 25000) {
            return fail("image calibration timeout", 0x3B, 0, calibration, 0x20);
        }
        calibration = readRegister(0x3B);
    }
    return restartReceive();
}

ReceiveResult Sx1278Receiver::poll(RadioPacket &packet) {
    // These readbacks also catch a disconnected, reset, or wedged SPI device.
    const uint8_t actual_version = readRegister(version_register);
    if (actual_version != chip_version || chip_version != 0x12) {
        fail("chip version", version_register, 0x12, actual_version);
        return ReceiveResult::error;
    }
    const uint8_t actual_mode = readRegister(mode_register);
    constexpr uint8_t expected_mode = low_frequency_mode | static_cast<uint8_t>(OperatingMode::receive);
    if ((actual_mode & receive_mode_readback_mask) != (expected_mode & receive_mode_readback_mask)) {
        fail("receive mode", mode_register, expected_mode, actual_mode,
             receive_mode_readback_mask);
        return ReceiveResult::error;
    }
    const uint8_t flags_1 = readRegister(irq_flags_1_register);
    const uint8_t flags_2 = readRegister(irq_flags_2_register);
    if (flags_1 == 0xFF || flags_2 == 0xFF) {
        fail("IRQ SPI read", flags_1 == 0xFF ? irq_flags_1_register : irq_flags_2_register,
             0, 0xFF);
        return ReceiveResult::error;
    }
    if (flags_2 & fifo_overrun_flag) {
        return restartReceive() ? ReceiveResult::recovered : ReceiveResult::error;
    }
    if (!receiving_packet && (flags_1 & sync_match_flag)) {
        receiving_packet = true;
        packet_started_ms = millis();
        packet_rssi_dbm = -readRegister(rssi_register) / 2.0f;
    }
    if (flags_2 & payload_ready_flag) {
        // Stop RX before touching the FIFO; rearm before caller logs/draws.
        const float rssi_dbm = receiving_packet ? packet_rssi_dbm : -readRegister(rssi_register) / 2.0f;
        if (!setMode(OperatingMode::standby)) return ReceiveResult::error;
        for (uint8_t &value : packet.bytes) {
            if (readRegister(irq_flags_2_register) & fifo_empty_flag) {
                return restartReceive() ? ReceiveResult::recovered : ReceiveResult::error;
            }
            value = readRegister(fifo_register);
        }
        packet.rssi_dbm = rssi_dbm;
        packet.link_quality = 0;
        packet.has_link_quality = false;  // FSK provides RSSI, not CC1101 LQI.
        return restartReceive() ? ReceiveResult::packet : ReceiveResult::error;
    }
    // A normal payload lasts about 2.2 ms after sync. Recover false syncs or
    // truncated receptions without periodically interrupting an idle channel.
    if (receiving_packet && millis() - packet_started_ms > 20) {
        return restartReceive() ? ReceiveResult::recovered : ReceiveResult::error;
    }
    return ReceiveResult::none;
}

#endif  // FIREFLY_STANDALONE_RECEIVER
