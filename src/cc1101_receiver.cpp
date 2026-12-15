#include "cc1101_receiver.h"

#include <SPI.h>
#include "pins.h"

#if !FIREFLY_STANDALONE_RECEIVER
namespace {
constexpr uint8_t reset_command = 0x30;
constexpr uint8_t receive_command = 0x34;
constexpr uint8_t idle_command = 0x36;
constexpr uint8_t flush_receive_command = 0x3A;
constexpr uint8_t receive_bytes_register = 0x3B;
constexpr uint8_t radio_state_register = 0x35;
constexpr uint8_t fifo_address = 0x3F;
constexpr uint8_t idle_state = 0x01;
constexpr uint8_t receive_state = 0x0D;
constexpr size_t fifo_packet_length = firefly::packet_length + 2;  // RSSI and LQI
const SPISettings spi_settings(4000000, MSBFIRST, SPI_MODE0);

struct RegisterSetting { uint8_t address; uint8_t value; };

// CC1101 datasheet SWRS061I. Fixed length retains all 11 post-sync bytes,
// including the captured length byte and CRC; native CRC/whitening are off.
constexpr RegisterSetting settings[] = {
    {0x00, 0x2E},  // IOCFG2: unused, high impedance
    {0x02, 0x06},  // IOCFG0: high from sync until packet completion
    {0x03, 0x07},  // FIFOTHR
    {0x04, 0x2D}, {0x05, 0xD4},  // SYNC1, SYNC0
    {0x06, firefly::packet_length},
    {0x07, 0x04},  // PKTCTRL1: append RSSI/LQI; no address/CRC filtering
    {0x08, 0x00},  // PKTCTRL0: fixed length, no native CRC/FEC/whitening
    {0x0A, 0x00},  // CHANNR: base frequency
    {0x0B, 0x06}, {0x0C, 0x00},  // FSCTRL1/0
    {0x10, 0x6A}, {0x11, 0x92},  // 270.833 kHz bandwidth, 39.871 kbit/s
    {0x12, 0x02},  // MDMCFG2: 2-FSK, 16/16-bit sync, Manchester off
    {0x13, 0x22}, {0x14, 0xF8},  // MDMCFG1/0: FEC off
    {0x15, 0x51},  // DEVIATN: 57.129 kHz (nearest setting to measured deviation)
    {0x16, 0x07},  // MCSM2: no automatic RX timeout
    {0x17, 0x00},  // MCSM1: enter IDLE after each received frame
    {0x18, 0x18},  // MCSM0: calibrate when entering RX from IDLE
    {0x19, 0x16}, {0x1A, 0x6C},  // FOCCFG, BSCFG
    {0x1B, 0x43}, {0x1C, 0x40}, {0x1D, 0x91},  // AGCCTRL2/1/0
    {0x21, 0x56},  // FREND1
    {0x23, 0xE9}, {0x24, 0x2A}, {0x25, 0x00}, {0x26, 0x1F},
    {0x2C, 0x81}, {0x2D, 0x35}, {0x2E, 0x09},  // TEST2/1/0
};
}  // namespace

bool Cc1101Receiver::select() {
    SPI.beginTransaction(spi_settings);
    digitalWrite(cc1101_cs_pin, LOW);
    const uint32_t started_us = micros();
    while (digitalRead(cc1101_miso_pin) == HIGH) {
        if (micros() - started_us > 2000) {
            deselect();
            return false;
        }
    }
    return true;
}

void Cc1101Receiver::deselect() {
    digitalWrite(cc1101_cs_pin, HIGH);
    SPI.endTransaction();
}

bool Cc1101Receiver::strobe(uint8_t command) {
    if (!select()) return false;
    SPI.transfer(command);
    deselect();
    return true;
}

bool Cc1101Receiver::writeRegister(uint8_t address, uint8_t value) {
    if (!select()) return false;
    SPI.transfer(address);
    SPI.transfer(value);
    deselect();
    return true;
}

bool Cc1101Receiver::readRegister(uint8_t address, uint8_t &value, bool status) {
    if (!select()) return false;
    SPI.transfer(address | (status ? 0xC0 : 0x80));
    value = SPI.transfer(0);
    deselect();
    return true;
}

bool Cc1101Receiver::restartReceive() {
    receiving_packet = false;
    if (!strobe(idle_command)) return false;
    const uint32_t started_us = micros();
    uint8_t state = 0;
    do {
        if (!readRegister(radio_state_register, state, true)) return false;
        if (micros() - started_us > 5000) return false;
    } while ((state & 0x1F) != idle_state);
    if (!strobe(flush_receive_command) || !strobe(receive_command)) return false;
    const uint32_t receive_started_us = micros();
    do {
        if (!readRegister(radio_state_register, state, true)) return false;
        if (micros() - receive_started_us > 10000) return false;
    } while ((state & 0x1F) != receive_state);
    return true;
}

bool Cc1101Receiver::begin() {
    pinMode(cc1101_cs_pin, OUTPUT);
    digitalWrite(cc1101_cs_pin, HIGH);
    pinMode(cc1101_gdo0_pin, INPUT);
    SPI.begin(cc1101_sck_pin, cc1101_miso_pin, cc1101_mosi_pin, cc1101_cs_pin);
    // Manual power-on reset sequence, independent of the module's reset circuit.
    digitalWrite(cc1101_cs_pin, LOW);
    delayMicroseconds(10);
    digitalWrite(cc1101_cs_pin, HIGH);
    delayMicroseconds(45);
    if (!select()) return false;
    SPI.transfer(reset_command);
    const uint32_t reset_started_us = micros();
    while (digitalRead(cc1101_miso_pin) == HIGH) {
        if (micros() - reset_started_us > 10000) {
            deselect();
            return false;
        }
    }
    deselect();
    if (!readRegister(0x31, chip_version, true) || chip_version == 0 || chip_version == 0xFF) {
        return false;
    }
    for (const RegisterSetting &setting : settings) {
        if (!writeRegister(setting.address, setting.value)) return false;
        uint8_t actual_value = 0;
        if (!readRegister(setting.address, actual_value) || actual_value != setting.value) {
            return false;
        }
    }
    constexpr uint32_t frequency_word =
        (static_cast<uint64_t>(FIREFLY_FREQUENCY_HZ) * 65536 + 13000000) / 26000000;
    for (uint8_t index = 0; index < 3; ++index) {
        const uint8_t value = (frequency_word >> (16 - 8 * index)) & 0xFF;
        if (!writeRegister(0x0D + index, value)) return false;
        uint8_t actual_value = 0;
        if (!readRegister(0x0D + index, actual_value) || actual_value != value) return false;
    }
    return restartReceive();
}

ReceiveResult Cc1101Receiver::poll(RadioPacket &packet) {
    uint8_t available_bytes = 0;
    uint8_t state = 0;
    if (!readRegister(radio_state_register, state, true) ||
        !readRegister(receive_bytes_register, available_bytes, true)) return ReceiveResult::error;
    state &= 0x1F;
    if ((available_bytes & 0x80) || state == 0x11) {
        return restartReceive() ? ReceiveResult::recovered : ReceiveResult::error;
    }
    // RXOFF_MODE=IDLE makes FIFO contents stable before reading a whole packet.
    if (state == idle_state && (available_bytes & 0x7F) >= fifo_packet_length) {
        uint8_t fifo_bytes[fifo_packet_length];
        if (!select()) return ReceiveResult::error;
        SPI.transfer(fifo_address | 0xC0);
        for (uint8_t &value : fifo_bytes) value = SPI.transfer(0);
        deselect();
        for (size_t index = 0; index < firefly::packet_length; ++index) {
            packet.bytes[index] = fifo_bytes[index];
        }
        const int raw_rssi = fifo_bytes[firefly::packet_length];
        packet.rssi_dbm = (raw_rssi >= 128 ? raw_rssi - 256 : raw_rssi) / 2.0f - 74.0f;
        packet.link_quality = fifo_bytes[firefly::packet_length + 1] & 0x7F;
        packet.has_link_quality = true;
        return restartReceive() ? ReceiveResult::packet : ReceiveResult::error;
    }
    if (digitalRead(cc1101_gdo0_pin) == HIGH && !receiving_packet) {
        receiving_packet = true;
        packet_started_ms = millis();
    }
    if (state == idle_state || (receiving_packet && millis() - packet_started_ms > 20)) {
        return restartReceive() ? ReceiveResult::recovered : ReceiveResult::error;
    }
    return ReceiveResult::none;
}
#endif
