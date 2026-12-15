#include "led_strip.h"

#include <Arduino.h>
#include "pins.h"
#if !FIREFLY_STANDALONE_RECEIVER
#include <HomeSpan.h>
#endif
#include "led_strip_logic.h"

namespace {
firefly::LedStripButtonRouter router;
firefly::LedStripWiredButton wired_button;

struct UpperAccent
#if !FIREFLY_STANDALONE_RECEIVER
    : Service::LightBulb
#endif
{
#if FIREFLY_STANDALONE_RECEIVER
    bool on_value = false;
    float brightness_value = 100;
#else
    SpanCharacteristic *on = new Characteristic::On(false);
    SpanCharacteristic *brightness = new Characteristic::Brightness(100);
#endif
    // UpperAccent is only constructed when led_strip_enabled is true.
#if FIREFLY_STANDALONE_RECEIVER
    bool pwm_ready = false;
#else
    LedPin output{static_cast<uint8_t>(led_drive_pin), 0, firefly::LedStripFade::pwm_frequency};
#endif
    firefly::LedStripFade fade;
    firefly::LedStripOffHold off_hold;
    float last_duty = 0;

    UpperAccent() {
#if FIREFLY_STANDALONE_RECEIVER
        // Reserve an independent PWM channel from the onboard indicator.
        pwm_ready = ledcAttachChannel(led_drive_pin, strip_pwm_frequency,
                                      strip_pwm_resolution_bits, strip_pwm_channel);
        if (pwm_ready) ledcWrite(led_drive_pin, 0);
        const bool output_ready = pwm_ready;
#else
        new Characteristic::Name(firefly::led_strip_name);
        brightness->setRange(0, 100, 1);
        const bool output_ready = output;
#endif
        if (!output_ready) Serial.printf("ERROR: %s PWM initialization failed.\n", firefly::led_strip_name);
    }

#if !FIREFLY_STANDALONE_RECEIVER
    boolean update() override {
        off_hold.cancel();
        fade.set(on->getNewVal<bool>(), brightness->getNewVal<float>(),
                 brightness->updated(), millis());
        return true;
    }
#endif

    bool isOn() const {
#if FIREFLY_STANDALONE_RECEIVER
        return on_value;
#else
        return on->getVal<bool>();
#endif
    }

    void setOn(bool value) {
#if FIREFLY_STANDALONE_RECEIVER
        on_value = value;
#else
        on->setVal(value);
#endif
    }

    float brightnessValue() const {
#if FIREFLY_STANDALONE_RECEIVER
        return brightness_value;
#else
        return brightness->getVal<float>();
#endif
    }

    void setBrightness(float value) {
#if FIREFLY_STANDALONE_RECEIVER
        brightness_value = value;
#else
        brightness->setVal(value);
#endif
    }

    void toggle(const char *source, size_t source_index) {
        const bool next_on = !isOn();
        // Every panel/wired turn-on selects 100%, including after a 50% hold.
        if (next_on) setBrightness(100);
        setOn(next_on);
        const uint32_t now_ms = millis();
        fade.set(next_on, 100, false, now_ms);
        off_hold.begin(!next_on, source_index, now_ms);
        if (!next_on) {
            // Protect the 50% floor until release or the hold decision. This
            // also avoids dipping off first when starting from a dim level.
            fade.set(true, off_hold.pendingTarget(fade.level()), false, now_ms);
        }
        Serial.printf("  %s %s source=%s brightness=%d%%\n", firefly::led_strip_name,
                      next_on ? "ON" : "OFF", source, static_cast<int>(brightnessValue()));
    }

    void poll() {
        const uint32_t now_ms = millis();
        const bool still_down = off_hold.source() == firefly::LedStripOffHold::wired_source ?
                                wired_button.isDown() : router.isDown(off_hold.source(), now_ms);
        if (off_hold.isPending() && !still_down) {
            // A short press (or lost RF contact) completes the original off fade.
            fade.set(false, brightnessValue(), false, now_ms);
        }
        if (off_hold.update(still_down, now_ms)) {
            setBrightness(firefly::LedStripOffHold::hold_brightness);
            setOn(true);
            // Continue toward 50% at the normal fade rate instead of going to 0.
            fade.set(true, firefly::LedStripOffHold::hold_brightness, false, now_ms);
            Serial.printf("  %s HOLD: stopping fade at %u%%.\n", firefly::led_strip_name,
                          static_cast<unsigned>(firefly::LedStripOffHold::hold_brightness));
        }
        fade.tick(now_ms);
        const float duty = fade.duty();
        if (duty != last_duty) {
#if FIREFLY_STANDALONE_RECEIVER
            if (pwm_ready) {
                constexpr uint32_t maximum_duty = (1UL << strip_pwm_resolution_bits) - 1;
                ledcWrite(led_drive_pin,
                          static_cast<uint32_t>(duty * maximum_duty / 100.0f + 0.5f));
            }
#else
            output.set(duty);
#endif
            last_duty = duty;
        }
    }
};

UpperAccent *strip = nullptr;
}  // namespace

void initializeLedStripPins() {
    if constexpr (!led_strip_enabled) return;
    // Hold the MOSFET off before the startup flashes and controller setup.
    pinMode(led_drive_pin, OUTPUT);
    digitalWrite(led_drive_pin, LOW);
    if constexpr (toggle_button_gnd_pin >= 0) {
        pinMode(toggle_button_gnd_pin, OUTPUT);
        digitalWrite(toggle_button_gnd_pin, LOW);
    }
    pinMode(toggle_button_pin, INPUT_PULLUP);
    wired_button.begin(digitalRead(toggle_button_pin) == LOW, millis());
}

void beginLedStrip() {
    if constexpr (!led_strip_enabled) return;
    // TinyS3 callers create the bridged light accessory first. Standalone
    // boards construct a local controller with no HomeKit services.
    strip = new UpperAccent();
    Serial.printf("%s: MOSFET PWM GPIO%d, active-low toggle button GPIO%u, switch ground ",
                  firefly::led_strip_name, led_drive_pin, toggle_button_pin);
    if constexpr (toggle_button_gnd_pin >= 0) {
        Serial.printf("GPIO%d.\n", toggle_button_gnd_pin);
    } else {
        Serial.println("GND.");
    }
}

void handleLedStripPacket(const firefly::Packet &packet) {
    if (!strip) return;
    router.onPacket(packet, millis(), [](size_t index) {
        char source[48];
        firefly::formatPanelButtonName(firefly::local_led_buttons[index], source, sizeof(source));
        strip->toggle(source, index);
    });
}

void pollLedStrip() {
    if constexpr (!led_strip_enabled) return;
    if (!strip) return;
    if (wired_button.update(digitalRead(toggle_button_pin) == LOW, millis())) {
        strip->toggle("wired button", firefly::LedStripOffHold::wired_source);
    }
    strip->poll();
}

uint8_t ledStripIndicatorWhite() {
    return strip ? firefly::stripIndicatorWhite(strip->fade.level()) : 0;
}
