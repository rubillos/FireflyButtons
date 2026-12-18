// Run the actual board UI against simulated GPIO/I2C/OLED hardware:
// clang++ -std=c++17 -Wall -Wextra -Werror -DFIREFLY_BOARD_HELTEC_V2=1 \
//   -Itest/board_ui_stubs -Isrc src/board_ui.cpp test/check_board_ui.cpp \
//   -o /tmp/check_board_ui && /tmp/check_board_ui
// Repeat with -DFIREFLY_BOARD_LILYGO_LORA32=1 for the LILYGO configuration.

#include <Arduino.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "battery_monitor.h"
#include "board_ui.h"
#include "panel_defs.h"
#include "pins.h"

namespace {
struct GpioEvent {
    bool sets_mode;
    uint8_t pin;
    uint8_t value;
};
struct TextWrite {
    int16_t position_x;
    int16_t position_y;
    std::string text;
    uint8_t height;
};

uint32_t simulated_ms = 0;
firefly::BatteryStatus simulated_battery_status{};
std::vector<GpioEvent> gpio_events;
std::vector<std::vector<uint8_t>> wire_transmissions;
std::vector<uint8_t> current_transmission;
std::vector<TextWrite> text_writes;
std::string serial_output;
Adafruit_SSD1306 *display_instance = nullptr;
int wire_sda_pin = -1;
int wire_scl_pin = -1;
uint32_t wire_clock_hz = 0;
uint16_t wire_timeout_ms = 0;
uint32_t displayed_frames = 0;
bool display_begin_called = false;
bool fail_next_wire_transmission = false;
bool pwm_write_succeeds = true;
uint32_t pwm_duty = 0;
uint32_t pwm_frequency = 0;
uint32_t pwm_detach_count = 0;

std::string rowText(int16_t row_y) {
    std::string text;
    for (const TextWrite &entry : text_writes) {
        if (entry.position_y == row_y) text += entry.text;
    }
    return text;
}

bool framebufferPixel(uint8_t position_x, uint8_t position_y) {
    assert(display_instance != nullptr && position_x < 128 && position_y < 64);
    const uint8_t byte = display_instance->getBuffer()[position_x + (position_y / 8) * 128];
    return (byte & (1U << (position_y % 8))) != 0;
}

size_t litPixels(uint8_t left, uint8_t top, uint8_t right, uint8_t bottom) {
    size_t count = 0;
    for (uint8_t position_y = top; position_y <= bottom; ++position_y) {
        for (uint8_t position_x = left; position_x <= right; ++position_x) {
            if (framebufferPixel(position_x, position_y)) ++count;
        }
    }
    return count;
}

void assertTextAboveBattery() {
    for (const TextWrite &entry : text_writes) {
        if (entry.text.empty()) continue;
        if (entry.position_y >= 57) {
            assert(battery_voltage_display_enabled);
            // Receiver voltage uses the compact footer font immediately left
            // of the battery, making room for the bolt only when it is drawn.
            assert(entry.height == 5 && entry.position_y + entry.height <= 64);
            assert(entry.position_x >= 0);
            const size_t right_edge = entry.position_x + entry.text.size() * 4;
            assert(right_edge <= 108);
            if (litPixels(98, 58, 107, 62) != 0) assert(right_edge <= 96);
            continue;
        }
        // The final ordinary-font row starts at 45 and ends at 52. The battery
        // starts at 57, so all packet details remain readable at full width.
        assert(entry.position_y + entry.height <= 53);
    }
}

void assertVoltageText(const char *expected, uint16_t expected_right_edge = 108) {
    if (!battery_voltage_display_enabled) expected = "";
    size_t voltage_entries = 0;
    for (const TextWrite &entry : text_writes) {
        if (entry.position_y < 57 || entry.text.empty()) continue;
        ++voltage_entries;
        assert(entry.text == expected && entry.position_y == 58 && entry.height == 5);
        assert(entry.position_x + entry.text.size() * 4 == expected_right_edge);
    }
    assert(voltage_entries == (expected[0] == '\0' ? 0U : 1U));
    assertTextAboveBattery();
}

void assertBatteryOutlineAndFill(uint8_t filled_columns) {
    assert(filled_columns <= 12);
    for (uint8_t position_x = 110; position_x <= 125; ++position_x) {
        assert(framebufferPixel(position_x, 57));
        assert(framebufferPixel(position_x, 63));
    }
    for (uint8_t position_y = 57; position_y <= 63; ++position_y) {
        assert(framebufferPixel(110, position_y));
        assert(framebufferPixel(125, position_y));
    }
    assert(framebufferPixel(126, 60) && framebufferPixel(127, 60));
    for (uint8_t position_y = 59; position_y <= 61; ++position_y) {
        assert(!framebufferPixel(111, position_y));
        assert(!framebufferPixel(124, position_y));
        for (uint8_t column = 0; column < 12; ++column) {
            assert(framebufferPixel(112 + column, position_y) == (column < filled_columns));
        }
    }
    assert(litPixels(98, 56, 127, 56) == 0);
    assertTextAboveBattery();
}

size_t dataBytesSince(size_t first_transmission) {
    size_t count = 0;
    for (size_t index = first_transmission; index < wire_transmissions.size(); ++index) {
        const auto &bytes = wire_transmissions[index];
        if (!bytes.empty() && bytes[0] == 0x40) count += bytes.size() - 1;
    }
    return count;
}

void finishDisplayFrame() {
    for (size_t chunk_index = 0; chunk_index < 31; ++chunk_index) {
        const size_t before_poll = wire_transmissions.size();
        pollBoardDisplay();
        // Every poll transfers one 32-byte framebuffer chunk, with occasional
        // page-address commands. No call blocks for a complete 1 KiB screen.
        assert(dataBytesSince(before_poll) == 32);
    }
}

void renderAtNextInterval() {
    simulated_ms += display_update_interval_ms;
    const size_t before_frame = wire_transmissions.size();
    pollBoardDisplay();
    assert(dataBytesSince(before_frame) == 32);
    finishDisplayFrame();
    assert(dataBytesSince(before_frame) == 1024);
}

void renderAtTime(uint32_t frame_ms) {
    assert(frame_ms - simulated_ms >= display_update_interval_ms);
    simulated_ms = frame_ms - display_update_interval_ms;
    renderAtNextInterval();
}

void assertNoRenderAtTime(uint32_t frame_ms) {
    assert(frame_ms - simulated_ms >= display_update_interval_ms);
    simulated_ms = frame_ms;
    const size_t before_poll = wire_transmissions.size();
    const uint32_t before_frames = displayed_frames;
    pollBoardDisplay();
    assert(wire_transmissions.size() == before_poll && displayed_frames == before_frames);
}
}  // namespace

FakeSerial Serial;
TwoWire Wire;

const firefly::BatteryStatus &boardBatteryStatus() { return simulated_battery_status; }

void pinMode(uint8_t pin, uint8_t mode) {
    assert(pin < 40);  // Reject unsigned conversion of the optional -1 pins.
    gpio_events.push_back({true, pin, mode});
}
void digitalWrite(uint8_t pin, uint8_t value) {
    assert(pin < 40);
    gpio_events.push_back({false, pin, value});
}
uint32_t millis() { return simulated_ms; }
void delay(uint32_t duration_ms) { simulated_ms += duration_ms; }

bool ledcAttachChannel(uint8_t pin, uint32_t frequency, uint8_t resolution, uint8_t channel) {
    assert(pin == onboard_led_pin);
    assert(frequency == indicator_pwm_frequency);
    assert(resolution == indicator_pwm_resolution_bits);
    assert(channel == indicator_pwm_channel);
    pwm_frequency = frequency;
    return true;
}
bool ledcWrite(uint8_t pin, uint32_t duty) {
    assert(pin == onboard_led_pin);
    if (!pwm_write_succeeds) return false;
    pwm_duty = duty;
    return true;
}
bool ledcDetach(uint8_t pin) {
    assert(pin == onboard_led_pin);
    ++pwm_detach_count;
    return true;
}
uint32_t ledcRead(uint8_t pin) {
    assert(pin == onboard_led_pin);
    return pwm_duty;
}
uint32_t ledcReadFreq(uint8_t pin) {
    assert(pin == onboard_led_pin);
    return pwm_frequency;
}

size_t FakeSerial::printf(const char *format, ...) {
    char buffer[512];
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    assert(length >= 0 && static_cast<size_t>(length) < sizeof(buffer));
    serial_output += buffer;
    return static_cast<size_t>(length);
}
size_t FakeSerial::println(const char *message) {
    serial_output += message;
    serial_output += '\n';
    return strlen(message) + 1;
}

bool TwoWire::begin(int sda_pin, int scl_pin, uint32_t clock_hz) {
    wire_sda_pin = sda_pin;
    wire_scl_pin = scl_pin;
    wire_clock_hz = clock_hz;
    return true;
}
void TwoWire::setTimeOut(uint16_t timeout_ms) { wire_timeout_ms = timeout_ms; }
void TwoWire::beginTransmission(uint8_t address) {
    assert(address == oled_address);
    current_transmission.clear();
}
size_t TwoWire::write(uint8_t value) {
    current_transmission.push_back(value);
    return 1;
}
size_t TwoWire::write(const uint8_t *bytes, size_t length) {
    current_transmission.insert(current_transmission.end(), bytes, bytes + length);
    return length;
}
uint8_t TwoWire::endTransmission() {
    wire_transmissions.push_back(current_transmission);
    if (fail_next_wire_transmission) {
        fail_next_wire_transmission = false;
        return 2;
    }
    return 0;
}

Adafruit_SSD1306::Adafruit_SSD1306(uint8_t width, uint8_t height, TwoWire *wire,
                                 int8_t reset_pin, uint32_t clock_during, uint32_t clock_after)
    : width(width), height(height), wire(wire), reset_pin(reset_pin),
      clock_during(clock_during), clock_after(clock_after) {
    display_instance = this;
}
bool Adafruit_SSD1306::begin(uint8_t power_mode, uint8_t address, bool reset, bool begin_wire) {
    assert(power_mode == SSD1306_SWITCHCAPVCC && address == oled_address);
    assert(!reset && !begin_wire);  // Board-specific GPIO/I2C setup stays in board_ui.
    display_begin_called = true;
    return true;
}
void Adafruit_SSD1306::setTextSize(uint8_t size) { assert(size == 1); }
void Adafruit_SSD1306::setTextColor(uint16_t color) { assert(color == SSD1306_WHITE); }
void Adafruit_SSD1306::setTextWrap(bool wrap) { assert(!wrap); }
void Adafruit_SSD1306::setFont(const GFXfont *font) { selected_font = font; }
void Adafruit_SSD1306::getTextBounds(const char *text, int16_t origin_x, int16_t origin_y,
                                   int16_t *bounds_x, int16_t *bounds_y,
                                   uint16_t *text_width, uint16_t *text_height) {
    *bounds_x = origin_x;
    *bounds_y = origin_y;
    *text_width = static_cast<uint16_t>(strlen(text) * (selected_font ? 4 : 6));
    *text_height = selected_font ? 5 : 8;
}
void Adafruit_SSD1306::setCursor(int16_t position_x, int16_t position_y) {
    cursor_x = position_x;
    cursor_y = position_y;
}
size_t Adafruit_SSD1306::write(uint8_t character) {
    text_writes.push_back({cursor_x, cursor_y, std::string(1, static_cast<char>(character)),
                          static_cast<uint8_t>(selected_font ? 5 : 8)});
    cursor_x += selected_font ? 4 : 6;
    return 1;
}
size_t Adafruit_SSD1306::print(const char *text) {
    text_writes.push_back({cursor_x, cursor_y, text,
                          static_cast<uint8_t>(selected_font ? 5 : 8)});
    return strlen(text);
}
void Adafruit_SSD1306::clearDisplay() {
    ++displayed_frames;
    text_writes.clear();
    memset(framebuffer, 0, sizeof(framebuffer));
}
uint8_t *Adafruit_SSD1306::getBuffer() { return framebuffer; }

int main() {
    static_assert(FIREFLY_STANDALONE_RECEIVER, "Run this regression for a standalone board");
    beginBoardUi();
    assert(display_begin_called && display_instance != nullptr);
    assert(display_instance->width == 128 && display_instance->height == 64);
    assert(display_instance->wire == &Wire && display_instance->reset_pin == -1);
    assert(wire_sda_pin == oled_sda_pin && wire_scl_pin == oled_scl_pin);
    assert(wire_clock_hz == 400000 && wire_timeout_ms == display_i2c_timeout_ms);
    assert(display_instance->clock_during == wire_clock_hz);
    assert(display_instance->clock_after == wire_clock_hz);
    assert(gpio_events[0].sets_mode && gpio_events[0].pin == onboard_led_pin);
    assert(!gpio_events[1].sets_mode && gpio_events[1].pin == onboard_led_pin);
    assert(gpio_events[1].value == LOW);
#if FIREFLY_BOARD_LILYGO_LORA32
    static_assert(oled_sda_pin == 21 && oled_scl_pin == 22, "LILYGO OLED wiring");
    static_assert(oled_reset_pin == -1 && oled_power_pin == -1, "No LILYGO OLED control GPIOs");
    assert(gpio_events.size() == 2);  // Neither radio-reset GPIO23 nor OLED pins are driven.
#else
    assert(gpio_events.size() == 7);
    assert(gpio_events[2].sets_mode && gpio_events[2].pin == oled_reset_pin);
    assert(!gpio_events[3].sets_mode && gpio_events[3].pin == oled_reset_pin);
    assert(gpio_events[3].value == LOW);
    assert(gpio_events[4].sets_mode && gpio_events[4].pin == oled_power_pin);
    assert(!gpio_events[5].sets_mode && gpio_events[5].pin == oled_power_pin);
    assert(gpio_events[5].value == LOW);
    assert(!gpio_events[6].sets_mode && gpio_events[6].pin == oled_reset_pin);
    assert(gpio_events[6].value == HIGH);
#endif
    assert(wire_transmissions.size() == 34);
    assert(wire_transmissions[0].empty());  // Address probe.
    assert(wire_transmissions[1][0] == 0x00);
    assert(wire_transmissions[1][1] == SSD1306_DISPLAYOFF);
    assert(dataBytesSince(2) == 1024);
    for (size_t index = 2; index < wire_transmissions.size(); ++index) {
        const auto &bytes = wire_transmissions[index];
        assert(bytes.size() == 33 && bytes[0] == 0x40);
        assert(std::all_of(bytes.begin() + 1, bytes.end(), [](uint8_t value) { return value == 0; }));
    }

    pollBoardDisplay();
    assert(rowText(0) == "Firefly Decoder" && rowText(10).empty());
    assert(rowText(15) == "Starting...");
    assert(litPixels(98, 57, 127, 63) == 0);  // No invented status before a measurement.
    assertVoltageText("");
    finishDisplayFrame();
    const size_t after_startup = wire_transmissions.size();
    pollBoardDisplay();
    assert(wire_transmissions.size() == after_startup);

    showReceiverOnDisplay(true);
    simulated_ms += display_update_interval_ms - 1;
    pollBoardDisplay();
    assert(wire_transmissions.size() == after_startup);
    ++simulated_ms;
    pollBoardDisplay();
    finishDisplayFrame();
    assert(rowText(15) == "Listening...");

    // Changing only the board battery must refresh the screen even when no RF
    // packet or age counter has changed. Inspect the actual page-format bytes.
    simulated_battery_status = {true, 3300, 0, false};
    renderAtTime(1000);  // Visible half of the low-battery blink.
    assertBatteryOutlineAndFill(0);
    assertVoltageText("3.30v", 108);
    assert(litPixels(98, 58, 107, 62) == 0);
    simulated_battery_status = {true, 3800, 50, false};
    renderAtTime(1100);
    assertBatteryOutlineAndFill(6);
    assertVoltageText("3.80v", 108);
    simulated_battery_status.percent = 51;
    assertNoRenderAtTime(1200);  // Same visible fill does not need another transfer.
    simulated_battery_status = {true, 4200, 100, false};
    renderAtTime(1300);
    assertBatteryOutlineAndFill(12);
    assertVoltageText("4.20v", 108);

    simulated_battery_status.charging = true;
    renderAtTime(1400);
    assertBatteryOutlineAndFill(12);
    assert(litPixels(98, 58, 107, 62) != 0);
    assertVoltageText("4.20v", 96);
    // The bolt occupies its own region, with clear space before the battery.
    assert(litPixels(108, 57, 109, 63) == 0);
    simulated_battery_status.charging = false;
    renderAtTime(1500);
    assertBatteryOutlineAndFill(12);
    assert(litPixels(98, 58, 107, 62) == 0);
    assertVoltageText("4.20v", 108);

    // A battery update during the 32 incremental transfers belongs to the next
    // frame. Finishing the current frame must not mark that new state as shown.
    simulated_battery_status.charging = true;
    simulated_ms = 1600;
    const size_t before_battery_frame = wire_transmissions.size();
    pollBoardDisplay();
    assert(dataBytesSince(before_battery_frame) == 32);
    simulated_battery_status = {true, 3800, 50, false};
    finishDisplayFrame();
    assertBatteryOutlineAndFill(12);
    assert(litPixels(98, 58, 107, 62) != 0);
    assertVoltageText("4.20v", 96);  // Snapshot keeps room for its still-visible bolt.
    renderAtTime(1700);
    assertBatteryOutlineAndFill(6);
    assert(litPixels(98, 58, 107, 62) == 0);
    assertVoltageText("3.80v", 108);

    simulated_battery_status = {true, 3450, 9, true};
    renderAtTime(2000);
    assertBatteryOutlineAndFill(1);
    assert(litPixels(98, 58, 107, 62) != 0);
    assertVoltageText("3.45v", 96);
    renderAtTime(2500);
    assert(litPixels(98, 57, 127, 63) == 0);  // Whole icon and bolt blink together.
    assertVoltageText("3.45v", 108);  // Hidden bolt frees the space next to the battery.
    renderAtTime(3000);
    assertBatteryOutlineAndFill(1);
    assert(litPixels(98, 58, 107, 62) != 0);
    assertVoltageText("3.45v", 96);

    simulated_battery_status.percent = 10;
    // Ten percent stays visible during the formerly dark phase. The preceding
    // visible nine-percent icon has the same pixels, so no transfer is needed.
    assertNoRenderAtTime(3500);
    assertBatteryOutlineAndFill(1);
    assertNoRenderAtTime(4000);  // No blink transition at or above ten percent.
    simulated_battery_status.millivolts = 3454;
    assertNoRenderAtTime(4100);  // A change within the same rounded centivolt stays clean.
    assertVoltageText("3.45v", 96);
    simulated_battery_status.millivolts = 3455;
    if (battery_voltage_display_enabled) renderAtTime(4200);
    else assertNoRenderAtTime(4200);  // Hidden voltage must not dirty an unchanged icon.
    assertBatteryOutlineAndFill(1);
    assertVoltageText("3.46v", 96);
    simulated_battery_status.millivolts = 3844;
    if (battery_voltage_display_enabled) renderAtTime(4300);
    else assertNoRenderAtTime(4300);
    assertVoltageText("3.84v", 96);
    simulated_battery_status.millivolts = 3845;
    if (battery_voltage_display_enabled) renderAtTime(4400);
    else assertNoRenderAtTime(4400);
    assertVoltageText("3.85v", 96);

    simulated_battery_status.valid = false;
    renderAtTime(4500);
    assert(litPixels(98, 57, 127, 63) == 0);
    assertVoltageText("");
    simulated_battery_status.millivolts = 999;
    simulated_battery_status.percent = 90;
    simulated_battery_status.charging = false;
    assertNoRenderAtTime(4600);  // Invalid readings remain visually absent.
    simulated_battery_status = {true, 3800, 50, false};
    renderAtTime(4700);
    assertBatteryOutlineAndFill(6);
    assertVoltageText("3.80v", 108);

    const firefly::Packet packet{firefly::kitchen_panel_id, firefly::button_message_type,
                                {firefly::button_6_id, 0, 0, 0}};
    showPacketOnDisplay(&packet, -82.5f);
    renderAtNextInterval();
    assert(rowText(0) == "Firefly Decoder0s");
    assert(rowText(15) == "VALID: -82.5dBm");
    assert(rowText(25) == "TX: EAF97F (KITCHEN)");
    assert(rowText(35) == "Button: 6" && rowText(45) == "PRESS");
    assert(rowText(49).empty() && rowText(50).empty());
    assertBatteryOutlineAndFill(6);
    assertVoltageText("3.80v", 108);
    simulated_ms += 1000;
    pollBoardDisplay();
    finishDisplayFrame();
    assert(rowText(0) == "Firefly Decoder1s");
    showPacketOnDisplay(nullptr, -120.0f);
    renderAtNextInterval();
    assert(rowText(15) == "INVALID" && rowText(25).empty());
    assert(rowText(0) == "Firefly Decoder0s");

    showReceiverOnDisplay(false);
    simulated_ms += display_update_interval_ms;
    fail_next_wire_transmission = true;
    pollBoardDisplay();
    assert(serial_output.find("OLED I2C error; display disabled") != std::string::npos);
    const size_t after_error = wire_transmissions.size();
    simulated_ms += 1000;
    pollBoardDisplay();
    assert(wire_transmissions.size() == after_error);

    // A failed display must leave the status LED available, including the
    // direct startup indication and the existing PWM/fallback behavior.
    writeBoardIndicator(1, 0, 0);
    assert(gpio_events.back().pin == onboard_led_pin && gpio_events.back().value == HIGH);
    enableBoardIndicatorPwm();
    writeBoardIndicator(1, 2, 3);
    assert(pwm_duty == monochrome_indicator_min);
    pwm_write_succeeds = false;
    writeBoardIndicator(255, 0, 0);
    assert(pwm_detach_count == 1 && gpio_events.back().value == HIGH);
    writeBoardIndicator(0, 0, 0);
    assert(gpio_events.back().value == LOW);
    assert(displayed_frames >= 6);
    std::puts("Board UI GPIO/OLED/indicator regression passed");
}
