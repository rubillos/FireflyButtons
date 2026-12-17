#include <Arduino.h>
#include <string.h>

#include "radio_receiver.h"
#include "board_ui.h"
#include "battery_monitor.h"
#include "firefly_packet.h"
#include "panel_button_map.h"
#include "homekit_buttons.h"
#include "led_strip.h"
#include "pins.h"

namespace {
RadioReceiver receiver;
bool radio_ready = false;
uint32_t last_retry_ms = 0;
uint32_t valid_packets = 0;
uint32_t invalid_packets = 0;
uint32_t recoveries = 0;
uint32_t last_summary_ms = 0;

struct PanelState {
    bool used = false;
    uint32_t panel_id = 0;
    uint8_t data[4] = {};
    uint32_t last_seen_ms = 0;
};
PanelState panels[8];

enum class ButtonLedState { off, non_homekit, pressed, held, receiver_error };
ButtonLedState button_led_state = ButtonLedState::off;
uint8_t button_led_white = 0;
bool button_led_yellow = false;
bool button_led_red = false;

void flashStartupLed() {
    writeBoardIndicator(0, 0, 0);
    for (uint8_t flash_index = 0; flash_index < startup_flash_count; ++flash_index) {
        writeBoardIndicator(led_brightness, 0, led_brightness);
        delay(startup_flash_ms);
        writeBoardIndicator(0, 0, 0);
        delay(startup_flash_ms);
    }
}

void updateButtonLed() {
    ButtonLedState next_state = radio_ready ? ButtonLedState::off : ButtonLedState::receiver_error;
    const uint32_t now_ms = millis();
    if (radio_ready) {
        for (const PanelState &panel : panels) {
            // Clear stale indications if a release packet is lost.
            if (!panel.used || now_ms - panel.last_seen_ms > radio_timeout_ms) continue;
            const uint8_t mapped_mask = firefly::mappedButtonMask(panel.panel_id);
            // Mapped holds take priority over mapped presses and unmapped buttons.
            if (panel.data[1] & mapped_mask) {
                next_state = ButtonLedState::held;
                break;
            }
            if (panel.data[0] & mapped_mask) {
                next_state = ButtonLedState::pressed;
            } else if (((panel.data[0] | panel.data[1]) & ~mapped_mask) &&
                       next_state == ButtonLedState::off) {
                next_state = ButtonLedState::non_homekit;
            }
        }
    }
    const uint8_t next_white = next_state == ButtonLedState::off ? ledStripIndicatorWhite() : 0;
    // Lowest priority: a brief heartbeat only when neither RF nor strip white
    // needs the indicator. Keep the timer nonblocking for radio reception.
    const bool next_yellow = next_state == ButtonLedState::off && next_white == 0 &&
                             now_ms % off_flash_period_ms < off_flash_duration_ms;
    const bool next_red = next_state == ButtonLedState::receiver_error &&
                          now_ms % receiver_error_flash_period_ms < receiver_error_flash_duration_ms;
    if (next_state == button_led_state && next_white == button_led_white &&
        next_yellow == button_led_yellow && next_red == button_led_red) return;
    button_led_state = next_state;
    button_led_white = next_white;
    button_led_yellow = next_yellow;
    button_led_red = next_red;
    switch (button_led_state) {
        case ButtonLedState::off:
            if (next_yellow) {
                writeBoardIndicator(led_brightness, led_brightness, 0);
            } else {
                writeBoardIndicator(next_white, next_white, next_white);
            }
            break;
        case ButtonLedState::pressed:
            writeBoardIndicator(0, led_brightness, 0);
            break;
        case ButtonLedState::held:
            writeBoardIndicator(0, led_brightness, led_brightness);
            break;
        case ButtonLedState::non_homekit:
            writeBoardIndicator(0, 0, led_brightness);
            break;
        case ButtonLedState::receiver_error:
            writeBoardIndicator(next_red ? receiver_error_brightness : 0, 0, 0);
            break;
    }
}

constexpr const char *event_names[] = {"PRESS", "HOLD", "SHORT_RELEASE", "LONG_RELEASE"};

void printReceiverFailure() {
#if FIREFLY_STANDALONE_RECEIVER
    const Sx1278Failure &failure = receiver.failure();
    Serial.printf("  SX1278 %s: reg=0x%02X expected=0x%02X actual=0x%02X mask=0x%02X version=0x%02X\n",
                  failure.reason, failure.address, failure.expected, failure.actual,
                  failure.mask, receiver.version());
#endif
}

void printRawPacket(const RadioPacket &raw, const firefly::Packet *packet) {
    Serial.printf("[%lu ms] %s RSSI=%.1f dBm ",
                  static_cast<unsigned long>(millis()), packet ? "CRC OK" : "INVALID",
                  raw.rssi_dbm);
    if (raw.has_link_quality) Serial.printf("LQI=%u ", raw.link_quality);
    for (uint8_t value : raw.bytes) Serial.printf("%02X ", value);
    Serial.println();
}

void printPanelStatus(const firefly::Packet &packet) {
    // Tentative battery interpretation: last two payload bytes, little-endian mV.
    const uint16_t candidate_millivolts = firefly::candidateBatteryMillivolts(packet);
    Serial.printf("  %s panel=%06lX STATUS battery=%.3fV\n",
                  firefly::panelName(packet.panel_id), static_cast<unsigned long>(packet.panel_id),
                  candidate_millivolts / 1000.0);
}

void handlePacket(const RadioPacket &raw) {
    firefly::Packet packet;
    if (!firefly::decodePacket(raw.bytes, sizeof(raw.bytes), packet)) {
        ++invalid_packets;
        showPacketOnDisplay(nullptr, raw.rssi_dbm);
        printRawPacket(raw, nullptr);
        return;
    }
    ++valid_packets;
    showPacketOnDisplay(&packet, raw.rssi_dbm);
    if (packet.message_type == firefly::status_message_type) {
        printRawPacket(raw, &packet);
        printPanelStatus(packet);
        return;
    }
    // Preserve other unknown message types as raw output.
    if (packet.message_type != firefly::button_message_type) {
        printRawPacket(raw, &packet);
        return;
    }
    handleLedStripPacket(packet);
#if !FIREFLY_STANDALONE_RECEIVER
    handleHomeKitPacket(packet);
#endif
    PanelState *previous = nullptr;
    for (PanelState &panel : panels) {
        if (panel.used && panel.panel_id == packet.panel_id) previous = &panel;
    }
    if (!previous) {
        for (PanelState &panel : panels) {
            if (!panel.used) { previous = &panel; break; }
        }
    }
    if (!previous) {
        previous = &panels[0];
        for (PanelState &panel : panels) {
            if (millis() - panel.last_seen_ms > millis() - previous->last_seen_ms) previous = &panel;
        }
        *previous = PanelState{};
    }
    if (!previous->used || millis() - previous->last_seen_ms > radio_timeout_ms) {
        memset(previous->data, 0, sizeof(previous->data));
    }
    const bool changed = memcmp(previous->data, packet.data, sizeof(packet.data)) != 0;
    if (changed) {
        printRawPacket(raw, &packet);
        for (size_t event_index = 0; event_index < 4; ++event_index) {
            const uint8_t new_events = packet.data[event_index] & ~previous->data[event_index];
            for (size_t button_index = 0; button_index < 8; ++button_index) {
                if (new_events & firefly::button_masks[button_index]) {
                    Serial.printf("  %s panel=%06lX button=%u %s\n",
                                  firefly::panelName(packet.panel_id),
                                  static_cast<unsigned long>(packet.panel_id),
                                  static_cast<unsigned>(button_index + 1), event_names[event_index]);
                }
            }
        }
    }
    previous->used = true;
    previous->panel_id = packet.panel_id;
    previous->last_seen_ms = millis();
    memcpy(previous->data, packet.data, sizeof(packet.data));
}

void startReceiver() {
    last_retry_ms = millis();
    radio_ready = receiver.begin();
    showReceiverOnDisplay(radio_ready);
    if (radio_ready) {
        Serial.printf("%s version=0x%02X ready at %.6f MHz, 2-FSK.\n",
                      receiver_name, receiver.version(), FIREFLY_FREQUENCY_HZ / 1000000.0);
        Serial.println("Listening for packets; repeated events are suppressed.");
    } else {
        printReceiverFailure();
#if FIREFLY_STANDALONE_RECEIVER
        Serial.println("SX1278 initialization failed; retrying. See register diagnostic above.");
#else
        Serial.printf("%s initialization failed. Check board, power and radio wiring. Retrying.\n",
                      receiver_name);
#endif
    }
}
}  // namespace

void setup() {
    Serial.begin(115200);
    initializeLedStripPins();
    beginBoardUi();
    beginBatteryMonitor();
    flashStartupLed();
    enableBoardIndicatorPwm();

    Serial.printf("Firefly Buttons starting on %s.\n", board_name);
#if FIREFLY_STANDALONE_RECEIVER
    Serial.printf("Built-in SX1278 SPI: MOSI=%u MISO=%u SCK=%u CS=%u RESET=%u DIO0=%u\n",
                  sx1278_mosi_pin, sx1278_miso_pin, sx1278_sck_pin,
                  sx1278_cs_pin, sx1278_reset_pin, sx1278_dio0_pin);
#else
    Serial.printf("SPI pins: MOSI=%u MISO=%u SCK=%u CS=%u GDO0=%u\n",
                  cc1101_mosi_pin, cc1101_miso_pin, cc1101_sck_pin,
                  cc1101_cs_pin, cc1101_gdo0_pin);
#endif
#if FIREFLY_STANDALONE_RECEIVER
    beginLedStrip();
    Serial.println("Local receiver mode: HomeSpan, HomeKit and WiFi are disabled.");
#else
    beginHomeKit();
#endif
    startReceiver();
}

void loop() {
    pollLedStrip();
    if (!radio_ready) {
        if (millis() - last_retry_ms >= receiver_retry_ms) startReceiver();
    } else {
        RadioPacket packet;
        switch (receiver.poll(packet)) {
            case ReceiveResult::packet: handlePacket(packet); break;
            case ReceiveResult::recovered: ++recoveries; break;
            case ReceiveResult::error:
                radio_ready = false;
                last_retry_ms = millis();
                showReceiverOnDisplay(false);
                printReceiverFailure();
                Serial.printf("%s SPI/state error; receiver will restart.\n", receiver_name);
                break;
            case ReceiveResult::none: break;
        }
    }
    pollLedStrip();
    updateButtonLed();
#if !FIREFLY_STANDALONE_RECEIVER
    pollHomeKit();
#endif
    pollBatteryMonitor();
    pollBoardDisplay();
    if (millis() - last_summary_ms >= status_interval_ms) {
        last_summary_ms = millis();
        Serial.printf("Receiver=%s valid=%lu invalid=%lu recoveries=%lu\n",
                      radio_ready ? "listening" : "offline",
                      static_cast<unsigned long>(valid_packets),
                      static_cast<unsigned long>(invalid_packets),
                      static_cast<unsigned long>(recoveries));
#if FIREFLY_STANDALONE_RECEIVER
        const firefly::BatteryStatus &battery = boardBatteryStatus();
        if (battery.valid) {
            Serial.printf("Receiver battery=%.3fV level=%u%% charging_estimate=%s\n",
                          battery.millivolts / 1000.0, static_cast<unsigned>(battery.percent),
                          battery.charging ? "yes" : "no");
        } else {
            Serial.println("Receiver battery voltage unavailable.");
        }
#endif
    }
    delay(1);
}
