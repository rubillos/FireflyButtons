#include "board_ui.h"

#include <Arduino.h>
#include "pins.h"

#if FIREFLY_STANDALONE_RECEIVER
#include <Adafruit_SSD1306.h>
#include <Fonts/Picopixel.h>
#include <Wire.h>
#include <string.h>
#include "battery_display.h"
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
firefly::PacketReceptionAge packet_age;
firefly::BatteryDisplayState rendered_battery;
firefly::BatteryDisplayState shown_battery;
bool display_ready = false;
bool indicator_pwm_ready = false;
bool indicator_pwm_reported = false;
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

bool sendDisplayData(const uint8_t *data, size_t length) {
    Wire.beginTransmission(oled_address);
    Wire.write(static_cast<uint8_t>(0x40));
    Wire.write(data, length);
    return Wire.endTransmission() == 0;
}

bool clearDisplayMemory() {
    // Adafruit begin() ends with DISPLAYON without transferring its cleared
    // framebuffer. Blank controller RAM first so it cannot show power-up data.
    const uint8_t clear_commands[] = {
        SSD1306_DISPLAYOFF, SSD1306_MEMORYMODE, 0,
        SSD1306_COLUMNADDR, 0, oled_width - 1,
        SSD1306_PAGEADDR, 0, oled_height / 8 - 1,
    };
    if (!sendDisplayCommand(clear_commands, sizeof(clear_commands))) return false;
    const uint8_t blank_data[display_chunk_bytes] = {};
    for (uint16_t offset = 0; offset < oled_width * oled_height / 8;
         offset += sizeof(blank_data)) {
        if (!sendDisplayData(blank_data, sizeof(blank_data))) return false;
    }
    return true;
}

void drawDisplayHeader() {
    int16_t bounds_x = 0;
    int16_t bounds_y = 0;
    uint16_t age_width = 0;
    uint16_t age_height = 0;
    display.setFont(nullptr);
    display.getTextBounds(rendered_text.packet_age, 0, 0,
                          &bounds_x, &bounds_y, &age_width, &age_height);
    // Keep the full title at ordinary ages. A compact font lets longer
    // counters fit without covering it (e.g. after a day without a packet).
    const size_t title_width = strlen(rendered_text.lines[0]) * 6;
    const bool compact_age = title_width + age_width + 2 > oled_width;
    if (compact_age) {
        display.setFont(&Picopixel);
        display.getTextBounds(rendered_text.packet_age, 0, 0,
                              &bounds_x, &bounds_y, &age_width, &age_height);
    }
    const int16_t age_x = oled_width - age_width - bounds_x;
    const int16_t age_y = -bounds_y;
    const int16_t title_space = oled_width - age_width - 2;
    const size_t title_characters = title_space > 0 ? title_space / 6 : 0;
    display.setFont(nullptr);
    display.setCursor(0, 0);
    for (size_t index = 0; index < title_characters && rendered_text.lines[0][index]; ++index) {
        display.write(rendered_text.lines[0][index]);
    }
    display.setFont(compact_age ? &Picopixel : nullptr);
    display.setCursor(age_x, age_y);
    display.print(rendered_text.packet_age);
    display.setFont(nullptr);
}

void drawDisplayBattery() {
    if (battery_voltage_display_enabled && rendered_battery.centivolts != 0) {
        char voltage_text[8];
        snprintf(voltage_text, sizeof(voltage_text), "%u.%02uv",
                 static_cast<unsigned>(rendered_battery.centivolts / 100),
                 static_cast<unsigned>(rendered_battery.centivolts % 100));
        int16_t bounds_x = 0;
        int16_t bounds_y = 0;
        uint16_t text_width = 0;
        uint16_t text_height = 0;
        display.setFont(&Picopixel);
        display.getTextBounds(voltage_text, 0, 0, &bounds_x, &bounds_y,
                              &text_width, &text_height);
        // Keep a two-pixel gap to the battery, or to the bolt when it is shown.
        const int16_t right_edge = (rendered_battery.charging
            ? firefly::battery_bolt_left : firefly::battery_icon_left) - 2;
        display.setCursor(right_edge - text_width - bounds_x, 58 - bounds_y);
        display.print(voltage_text);
        display.setFont(nullptr);
    }
    firefly::drawBatteryIcon(display.getBuffer(), rendered_battery);
}
}  // namespace
#endif

void beginBoardUi() {
#if FIREFLY_STANDALONE_RECEIVER
    pinMode(onboard_led_pin, OUTPUT);
    digitalWrite(onboard_led_pin, LOW);
    // The existing startup flashes use full-brightness digital GPIO first.
    // This checks the LED path independently of PWM without adding a delay.
    Serial.printf("Status LED: GPIO%u active HIGH; startup flashes use direct GPIO.\n",
                  onboard_led_pin);
    // Heltec has reset and active-LOW Vext; LILYGO's OLED has neither GPIO.
    // Hold reset LOW before enabling power where those controls are present.
    if constexpr (oled_reset_pin >= 0) {
        pinMode(oled_reset_pin, OUTPUT);
        digitalWrite(oled_reset_pin, LOW);
    }
    if constexpr (oled_power_pin >= 0) {
        pinMode(oled_power_pin, OUTPUT);
        digitalWrite(oled_power_pin, LOW);
    }
    delay(10);
    if constexpr (oled_reset_pin >= 0) digitalWrite(oled_reset_pin, HIGH);
    delay(10);
    if (!Wire.begin(oled_sda_pin, oled_scl_pin, oled_i2c_clock)) {
        Serial.println("OLED I2C initialization failed; continuing without display.");
        return;
    }
    Wire.setTimeOut(display_i2c_timeout_ms);
    Wire.beginTransmission(oled_address);
    if (Wire.endTransmission() != 0 ||
        !clearDisplayMemory() ||
        !display.begin(SSD1306_SWITCHCAPVCC, oled_address, false, false)) {
        Serial.println("OLED not found, clear or allocation failed; continuing without display.");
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

void enableBoardIndicatorPwm() {
#if FIREFLY_STANDALONE_RECEIVER
    indicator_pwm_ready = ledcAttachChannel(onboard_led_pin, indicator_pwm_frequency,
                                           indicator_pwm_resolution_bits, indicator_pwm_channel);
    indicator_pwm_reported = false;
    if (indicator_pwm_ready) {
        // Startup finishes with the LED off. Normal indications resume in loop.
        writeBoardIndicator(0, 0, 0);
        if (indicator_pwm_ready) Serial.println("Status LED PWM attached.");
    } else {
        Serial.println("Status LED PWM initialization failed; using on/off indication.");
    }
#endif
}

void writeBoardIndicator(uint8_t red, uint8_t green, uint8_t blue) {
#if FIREFLY_STANDALONE_RECEIVER
    uint8_t brightness = red > green ? red : green;
    if (blue > brightness) brightness = blue;
    if (brightness != 0 && brightness < monochrome_indicator_min) {
        brightness = monochrome_indicator_min;
    }
    if (indicator_pwm_ready) {
        constexpr uint32_t maximum_duty = (1UL << indicator_pwm_resolution_bits) - 1;
        const uint32_t duty = (static_cast<uint32_t>(brightness) * maximum_duty + 127) / 255;
        if (ledcWrite(onboard_led_pin, duty)) {
            if (brightness != 0 && !indicator_pwm_reported) {
                Serial.printf("Status LED PWM: GPIO%u duty=%lu/%lu frequency=%lu Hz.\n",
                              onboard_led_pin, static_cast<unsigned long>(ledcRead(onboard_led_pin)),
                              static_cast<unsigned long>(maximum_duty),
                              static_cast<unsigned long>(ledcReadFreq(onboard_led_pin)));
                indicator_pwm_reported = true;
            }
            return;
        }
        Serial.println("Status LED PWM write failed; using on/off indication.");
        ledcDetach(onboard_led_pin);
        indicator_pwm_ready = false;
        pinMode(onboard_led_pin, OUTPUT);
    }
    digitalWrite(onboard_led_pin, brightness == 0 ? LOW : HIGH);
#else
    rgbLedWrite(RGB_BUILTIN, red, green, blue);
#endif
}

void showPacketOnDisplay(const firefly::Packet *packet, float rssi_dbm) {
#if FIREFLY_STANDALONE_RECEIVER
    // Both valid and invalid complete frames, including RF repeats, count.
    packet_age.onPacket(millis());
    pending_text = firefly::packetDisplayText(packet, rssi_dbm);
    packet_age.format(pending_text.packet_age, sizeof(pending_text.packet_age));
#else
    (void)packet;
    (void)rssi_dbm;
#endif
}

void showReceiverOnDisplay(bool ready) {
#if FIREFLY_STANDALONE_RECEIVER
    pending_text = firefly::receiverDisplayText(ready);
#else
    (void)ready;
#endif
}

void pollBoardDisplay() {
#if FIREFLY_STANDALONE_RECEIVER
    const uint32_t now_ms = millis();
    packet_age.update(now_ms);
    packet_age.format(pending_text.packet_age, sizeof(pending_text.packet_age));
    if (!display_ready) return;
    if (!flushing_display) {
        firefly::BatteryDisplayState pending_battery = firefly::batteryDisplayState(
            boardBatteryStatus(), now_ms, battery_low_percent, battery_blink_interval_ms);
        if constexpr (!battery_voltage_display_enabled) pending_battery.centivolts = 0;
        if (has_shown_text && memcmp(&pending_text, &shown_text, sizeof(pending_text)) == 0 &&
            pending_battery == shown_battery) return;
        if (now_ms - last_render_ms < display_update_interval_ms) return;
        last_render_ms = now_ms;
        rendered_text = pending_text;
        rendered_battery = pending_battery;
        display.clearDisplay();
        drawDisplayHeader();
        for (size_t line_index = 2; line_index < 6; ++line_index) {
            // Halve the blank spacer below the 10-pixel header row to 5 pixels.
            const int16_t row_y = 15 + (line_index - 2) * 10;
            display.setCursor(0, row_y);
            display.print(rendered_text.lines[line_index]);
        }
        drawDisplayBattery();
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
    if (!sendDisplayData(display.getBuffer() + display_offset, display_chunk_bytes)) {
        displayFailed();
        return;
    }
    display_offset += display_chunk_bytes;
    if (display_offset == oled_width * oled_height / 8) {
        shown_text = rendered_text;
        shown_battery = rendered_battery;
        has_shown_text = true;
        flushing_display = false;
    }
#endif
}
