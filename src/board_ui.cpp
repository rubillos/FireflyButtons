#include "board_ui.h"

#include <Arduino.h>
#include "pins.h"

#if FIREFLY_BOARD_HELTEC_V2
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <string.h>
#include "packet_display.h"

namespace {
constexpr uint8_t oled_width = 128;
constexpr uint8_t oled_height = 64;
constexpr uint32_t oled_i2c_clock = 400000;
constexpr uint8_t display_chunk_bytes = 32;
Adafruit_SSD1306 display(oled_width, oled_height, &Wire, -1, oled_i2c_clock, oled_i2c_clock);
firefly::PacketDisplayText pending_text;
firefly::PacketDisplayText rendered_text;
firefly::PacketDisplayText shown_text;
bool display_ready = false;
bool indicator_pwm_ready = false;
bool flushing_display = false;
bool has_shown_text = false;
uint16_t display_offset = 0;
uint32_t last_render_ms = 0;

void displayFailed() {
    display_ready = false;
    flushing_display = false;
    Serial.println("OLED I2C error; display disabled until restart.");
}

bool sendDisplayCommand(const uint8_t *commands, size_t length) {
    Wire.beginTransmission(oled_address);
    Wire.write(static_cast<uint8_t>(0x00));
    Wire.write(commands, length);
    return Wire.endTransmission() == 0;
}
}  // namespace
#endif

void beginBoardUi() {
#if FIREFLY_BOARD_HELTEC_V2
    pinMode(onboard_led_pin, OUTPUT);
    digitalWrite(onboard_led_pin, LOW);
    indicator_pwm_ready = ledcAttachChannel(onboard_led_pin, indicator_pwm_frequency,
                                           indicator_pwm_resolution_bits, indicator_pwm_channel);
    if (!indicator_pwm_ready) {
        Serial.println("Status LED PWM initialization failed; using on/off indication.");
    }
    // Vext is switched by a P-channel MOSFET and enables the OLED when LOW.
    pinMode(oled_power_pin, OUTPUT);
    digitalWrite(oled_power_pin, LOW);
    pinMode(oled_reset_pin, OUTPUT);
    digitalWrite(oled_reset_pin, HIGH);
    delay(1);
    digitalWrite(oled_reset_pin, LOW);
    delay(10);
    digitalWrite(oled_reset_pin, HIGH);
    delay(10);
    if (!Wire.begin(oled_sda_pin, oled_scl_pin, oled_i2c_clock)) {
        Serial.println("OLED I2C initialization failed; continuing without display.");
        return;
    }
    Wire.setTimeOut(display_i2c_timeout_ms);
    Wire.beginTransmission(oled_address);
    if (Wire.endTransmission() != 0 ||
        !display.begin(SSD1306_SWITCHCAPVCC, oled_address, false, false)) {
        Serial.println("OLED not found or allocation failed; continuing without display.");
        return;
    }
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);
    display_ready = true;
    pending_text = firefly::receiverDisplayText(false);
    snprintf(pending_text.lines[2], sizeof(pending_text.lines[2]), "Starting...");
    pending_text.lines[3][0] = '\0';
    last_render_ms = millis() - display_update_interval_ms;
#else
    pinMode(RGB_PWR, OUTPUT);
    digitalWrite(RGB_PWR, HIGH);
    delay(1);
    rgbLedWrite(RGB_BUILTIN, 0, 0, 0);
#endif
}

void writeBoardIndicator(uint8_t red, uint8_t green, uint8_t blue) {
#if FIREFLY_BOARD_HELTEC_V2
    uint8_t brightness = red > green ? red : green;
    if (blue > brightness) brightness = blue;
    if (brightness != 0 && brightness < monochrome_indicator_min) {
        brightness = monochrome_indicator_min;
    }
    if (indicator_pwm_ready) {
        constexpr uint32_t maximum_duty = (1UL << indicator_pwm_resolution_bits) - 1;
        ledcWrite(onboard_led_pin, (static_cast<uint32_t>(brightness) * maximum_duty + 127) / 255);
    } else {
        digitalWrite(onboard_led_pin, brightness == 0 ? LOW : HIGH);
    }
#else
    rgbLedWrite(RGB_BUILTIN, red, green, blue);
#endif
}

void showPacketOnDisplay(const firefly::Packet *packet, float rssi_dbm) {
#if FIREFLY_BOARD_HELTEC_V2
    pending_text = firefly::packetDisplayText(packet, rssi_dbm);
#else
    (void)packet;
    (void)rssi_dbm;
#endif
}

void showReceiverOnDisplay(bool ready) {
#if FIREFLY_BOARD_HELTEC_V2
    pending_text = firefly::receiverDisplayText(ready);
#else
    (void)ready;
#endif
}

void pollBoardDisplay() {
#if FIREFLY_BOARD_HELTEC_V2
    if (!display_ready) return;
    if (!flushing_display) {
        if (has_shown_text && memcmp(&pending_text, &shown_text, sizeof(pending_text)) == 0) return;
        const uint32_t now_ms = millis();
        if (now_ms - last_render_ms < display_update_interval_ms) return;
        last_render_ms = now_ms;
        rendered_text = pending_text;
        display.clearDisplay();
        for (size_t line_index = 0; line_index < 6; ++line_index) {
            display.setCursor(0, static_cast<int16_t>(line_index * 10));
            display.print(rendered_text.lines[line_index]);
        }
        display_offset = 0;
        flushing_display = true;
    }
    // Transfer at most 32 framebuffer bytes per loop, about 0.8 ms at 400 kHz.
    // Avoid display.display(), which blocks for a complete 1 KiB screen.
    if (display_offset % oled_width == 0) {
        const uint8_t page = display_offset / oled_width;
        const uint8_t address_commands[] = {
            SSD1306_COLUMNADDR, 0, oled_width - 1, SSD1306_PAGEADDR, page, page,
        };
        if (!sendDisplayCommand(address_commands, sizeof(address_commands))) {
            displayFailed();
            return;
        }
    }
    Wire.beginTransmission(oled_address);
    Wire.write(static_cast<uint8_t>(0x40));
    Wire.write(display.getBuffer() + display_offset, display_chunk_bytes);
    if (Wire.endTransmission() != 0) {
        displayFailed();
        return;
    }
    display_offset += display_chunk_bytes;
    if (display_offset == oled_width * oled_height / 8) {
        shown_text = rendered_text;
        has_shown_text = true;
        flushing_display = false;
    }
#endif
}
