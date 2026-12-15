// Compile the actual standalone implementation without HomeSpan headers:
// clang++ -std=c++17 -Wall -Wextra -Werror -DFIREFLY_BOARD_HELTEC_V2=1 \
//   -Itest/heltec_led_stubs -Isrc src/led_strip.cpp test/check_heltec_led_strip.cpp \
//   -o /tmp/check_heltec_led_strip
#include <Arduino.h>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string>

#include "led_strip.h"
#include "panel_defs.h"
#include "pins.h"

namespace {
struct PwmState {
    bool attached = false;
    uint32_t frequency = 0;
    uint8_t resolution = 0;
    uint8_t channel = 0;
    uint32_t duty = 0;
    size_t writes = 0;
};

std::array<uint8_t, 64> gpio_modes;
std::array<uint8_t, 64> gpio_levels;
std::array<PwmState, 64> pwm;
uint32_t now_ms = 0;
std::string serial_output;

void pollAt(uint32_t timestamp_ms) {
    now_ms = timestamp_ms;
    pollLedStrip();
}

void wiredAt(bool pressed, uint32_t timestamp_ms) {
    gpio_levels[toggle_button_pin] = pressed ? LOW : HIGH;
    pollAt(timestamp_ms);
}

void packetAt(uint32_t panel_id, uint8_t message_type, uint8_t press, uint8_t hold,
              uint8_t short_release, uint8_t long_release, uint32_t timestamp_ms) {
    now_ms = timestamp_ms;
    handleLedStripPacket({panel_id, message_type, {press, hold, short_release, long_release}});
    pollLedStrip();
}

void expectLogicalLevel(float level) {
    const auto &output = pwm[led_drive_pin];
    const double maximum_duty = (1UL << output.resolution) - 1;
    const double expected_duty = std::pow(level / 100.0, strip_gamma) * maximum_duty;
    assert(std::abs(static_cast<double>(output.duty) - expected_duty) <= 2);
    const unsigned expected_indicator = level <= 0 ? 0 :
                                        static_cast<unsigned>(std::ceil(level * indicator_white_max / 100.0));
    const unsigned actual_indicator = ledStripIndicatorWhite();
    if (actual_indicator != expected_indicator) {
        std::fprintf(stderr, "At %u ms, logical level %.3f: indicator %u, expected %u\n",
                     now_ms, level, actual_indicator, expected_indicator);
    }
    assert(actual_indicator == expected_indicator);
}
}  // namespace

FakeSerial Serial;
size_t FakeSerial::printf(const char *format, ...) {
    char buffer[512];
    va_list arguments;
    va_start(arguments, format);
    const int length = std::vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    assert(length >= 0 && static_cast<size_t>(length) < sizeof(buffer));
    serial_output += buffer;
    return static_cast<size_t>(length);
}
size_t FakeSerial::println(const char *message) {
    serial_output += message;
    serial_output += '\n';
    return std::string(message).size() + 1;
}
void pinMode(uint8_t pin, uint8_t mode) {
    assert(pin < gpio_modes.size());
    gpio_modes[pin] = mode;
}
void digitalWrite(uint8_t pin, uint8_t value) {
    assert(pin < gpio_levels.size());
    assert(gpio_modes[pin] == OUTPUT);
    gpio_levels[pin] = value;
}
int digitalRead(uint8_t pin) {
    assert(pin < gpio_levels.size());
    return gpio_levels[pin];
}
uint32_t millis() { return now_ms; }
bool ledcAttachChannel(uint8_t pin, uint32_t frequency, uint8_t resolution, uint8_t channel) {
    assert(pin < pwm.size());
    for (const auto &output : pwm) {
        if (output.attached) assert(output.channel != channel);
    }
    pwm[pin] = {true, frequency, resolution, channel, 0, 0};
    return true;
}
bool ledcWrite(uint8_t pin, uint32_t duty) {
    assert(pin < pwm.size() && pwm[pin].attached);
    assert(duty < (1UL << pwm[pin].resolution));
    pwm[pin].duty = duty;
    ++pwm[pin].writes;
    return true;
}

int main() {
    static_assert(FIREFLY_STANDALONE_RECEIVER && led_strip_enabled);
#if FIREFLY_BOARD_LILYGO_LORA32
    static_assert(led_drive_pin == 4 && toggle_button_pin == 13);
#else
    static_assert(led_drive_pin == 22 && toggle_button_pin == 23);
#endif
    static_assert(toggle_button_gnd_pin == -1);
    gpio_modes.fill(0xFF);
    gpio_levels.fill(HIGH);
    gpio_levels[toggle_button_pin] = LOW;  // Boot-held switch requires release.
    initializeLedStripPins();
    assert(gpio_modes[led_drive_pin] == OUTPUT && gpio_levels[led_drive_pin] == LOW);
    assert(gpio_modes[toggle_button_pin] == INPUT_PULLUP);
    beginLedStrip();  // Must start the strip without a HomeKit accessory.
    assert(pwm[led_drive_pin].attached);
    assert(pwm[led_drive_pin].frequency == strip_pwm_frequency);
    assert(pwm[led_drive_pin].resolution == strip_pwm_resolution_bits);
    assert(pwm[led_drive_pin].channel == strip_pwm_channel);
    expectLogicalLevel(0);
    pollAt(1000);
    expectLogicalLevel(0);
    wiredAt(false, 1000);
    pollAt(1020);

    wiredAt(true, 1100);
    pollAt(1119);
    expectLogicalLevel(0);  // Debounce has not completed.
    pollAt(1120);
    pollAt(1370);
    expectLogicalLevel(50);  // Halfway through the normal 500 ms fade up.
    pollAt(1620);
    expectLogicalLevel(100);
    wiredAt(false, 1630);
    pollAt(1650);

    wiredAt(true, 1700);
    pollAt(1720);  // Turning off arms the >800 ms hold decision.
    pollAt(2020);
    expectLogicalLevel(85);
    pollAt(2520);
    expectLogicalLevel(60);
    pollAt(2521);  // More than 800 ms selects 50% without another toggle.
    pollAt(2721);
    expectLogicalLevel(50);
    wiredAt(false, 2730);
    pollAt(2750);

    wiredAt(true, 2800);
    pollAt(2820);
    pollAt(2850);
    expectLogicalLevel(50);  // Pending off hold protects the 50% floor.
    wiredAt(false, 2900);  // Short release resumes the off fade.
    pollAt(3900);
    expectLogicalLevel(0);
    wiredAt(true, 4000);
    pollAt(4020);
    wiredAt(false, 4030);
    pollAt(4050);
    pollAt(4520);
    expectLogicalLevel(100);  // Turning on restores 100%, not the held 50%.

    packetAt(0x123456, 0xFA, 0x40, 0, 0, 0, 4600);
    packetAt(firefly::sofa_panel_id, 0xA5, 0x02, 0, 0, 0, 4610);
    packetAt(firefly::sofa_panel_id, 0xFA, 0x04, 0, 0, 0, 4620);
    expectLogicalLevel(100);  // Unknown/status/shade packets do not toggle.

    packetAt(firefly::sofa_panel_id, 0xFA, 0x02, 0, 0, 0, 4700);
    for (uint32_t timestamp_ms = 4750; timestamp_ms <= 5500; timestamp_ms += 50) {
        packetAt(firefly::sofa_panel_id, 0xFA, 0x02, 0, 0, 0, timestamp_ms);
    }
    expectLogicalLevel(60);
    pollAt(5501);
    pollAt(5701);
    expectLogicalLevel(50);  // RF repeats preserve continuity without toggling.
    packetAt(firefly::sofa_panel_id, 0xFA, 0, 0, 0, 0x02, 5710);
    packetAt(firefly::kitchen_panel_id, 0xFA, 0x40, 0, 0, 0, 5800);
    packetAt(firefly::kitchen_panel_id, 0xFA, 0, 0, 0x40, 0, 5850);
    pollAt(6850);
    expectLogicalLevel(0);
    packetAt(firefly::kitchen_panel_id, 0xFA, 0x40, 0, 0, 0, 6900);
    packetAt(firefly::kitchen_panel_id, 0xFA, 0, 0, 0x40, 0, 6950);
    pollAt(7400);
    expectLogicalLevel(100);
    assert(serial_output.find("HOLD") != std::string::npos);
    assert(serial_output.find("HomeKit") == std::string::npos);
    std::puts("Standalone strip startup, GPIO/PWM, wired/RF toggles, fades, hold, and filtering passed without HomeSpan.");
}
