#include "led_strip.h"

#include <Arduino.h>
#include <HomeSpan.h>
#include "led_strip_logic.h"
#include "pins.h"

namespace {
firefly::LedStripButtonRouter router;
firefly::LedStripWiredButton wired_button;

struct UpperAccent : Service::LightBulb {
    SpanCharacteristic *on = new Characteristic::On(false);
    SpanCharacteristic *brightness = new Characteristic::Brightness(100);
    // UpperAccent is only constructed when led_strip_enabled is true.
    LedPin output{static_cast<uint8_t>(led_drive_pin), 0, firefly::LedStripFade::pwm_frequency};
    firefly::LedStripFade fade;
    firefly::LedStripOffHold off_hold;
    float last_duty = 0;

    UpperAccent() {
        new Characteristic::Name(firefly::led_strip_name);
        brightness->setRange(0, 100, 1);
        if (!output) Serial.printf("ERROR: %s PWM initialization failed.\n", firefly::led_strip_name);
    }

    boolean update() override {
        off_hold.cancel();
        fade.set(on->getNewVal<bool>(), brightness->getNewVal<float>(),
                 brightness->updated(), millis());
        return true;
    }

    void toggle(const char *source, size_t source_index) {
        const bool next_on = !on->getVal<bool>();
        // Every panel/wired turn-on selects 100%, including after a 30% hold.
        if (next_on) brightness->setVal(100);
        on->setVal(next_on);
        const uint32_t now_ms = millis();
        fade.set(next_on, 100, false, now_ms);
        off_hold.begin(!next_on, source_index, now_ms);
        if (!next_on) {
            // Protect the 30% floor until release or the hold decision. This
            // also avoids dipping off first when starting from a dim level.
            fade.set(true, off_hold.pendingTarget(fade.level()), false, now_ms);
        }
        Serial.printf("  %s %s source=%s brightness=%d%%\n", firefly::led_strip_name,
                      next_on ? "ON" : "OFF", source, brightness->getVal<int>());
    }

    void poll() {
        const uint32_t now_ms = millis();
        const bool still_down = off_hold.source() == firefly::LedStripOffHold::wired_source ?
                                wired_button.isDown() : router.isDown(off_hold.source(), now_ms);
        if (off_hold.isPending() && !still_down) {
            // A short press (or lost RF contact) completes the original off fade.
            fade.set(false, brightness->getVal<float>(), false, now_ms);
        }
        if (off_hold.update(still_down, now_ms)) {
            brightness->setVal(firefly::LedStripOffHold::hold_brightness);
            on->setVal(true);
            // Continue toward 30% at the normal fade rate instead of going to 0.
            fade.set(true, firefly::LedStripOffHold::hold_brightness, false, now_ms);
            Serial.printf("  %s HOLD: stopping fade at %u%%.\n", firefly::led_strip_name,
                          static_cast<unsigned>(firefly::LedStripOffHold::hold_brightness));
        }
        fade.tick(now_ms);
        const float duty = fade.duty();
        if (duty != last_duty) {
            output.set(duty);
            last_duty = duty;
        }
    }
};

UpperAccent *strip = nullptr;
}  // namespace

void initializeLedStripPins() {
    if constexpr (!led_strip_enabled) return;
    // Hold the MOSFET off before the startup flashes and HomeSpan initialization.
    digitalWrite(led_drive_pin, LOW);
    pinMode(led_drive_pin, OUTPUT);
    digitalWrite(toggle_button_gnd_pin, LOW);
    pinMode(toggle_button_gnd_pin, OUTPUT);
    pinMode(toggle_button_pin, INPUT_PULLUP);
    wired_button.begin(digitalRead(toggle_button_pin) == LOW, millis());
}

void createLedStripService() {
    if constexpr (!led_strip_enabled) return;
    // The caller creates the light's bridged accessory and information service.
    strip = new UpperAccent();
    Serial.printf("%s: MOSFET PWM GPIO%d, active-low toggle button GPIO%u, switch ground GPIO%u.\n",
                  firefly::led_strip_name, led_drive_pin, toggle_button_pin, toggle_button_gnd_pin);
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
