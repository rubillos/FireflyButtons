#pragma once

#include <cmath>
#include "panel_button_map.h"

namespace firefly {

// Adapted from Home-LED v0.5's TINYS3 + PNGXPRS_UPPER_LED Device_LED path.
// Keep PWM, gamma, and fade behavior local, without its other device variants.
class LedStripFade {
public:
    static constexpr uint16_t pwm_frequency = 20000;
    static constexpr uint32_t update_interval_ms = 10;
    static constexpr uint32_t fade_up_ms = 500;
    static constexpr uint32_t fade_down_ms = 2000;
    static constexpr uint32_t fade_brightness_ms = 300;

    void set(bool on, float brightness, bool brightness_changed, uint32_t now_ms) {
        tick(now_ms);
        target = on ? brightness : 0;
        const float difference = target - current;
        // Brightness edits take 300 ms; on/off ramps use full-scale durations.
        rate = brightness_changed ? difference / fade_brightness_ms :
               (difference >= 0 ? 100.0f / fade_up_ms : -100.0f / fade_down_ms);
        last_update_ms = now_ms;
    }

    void tick(uint32_t now_ms) {
        const uint32_t elapsed = now_ms - last_update_ms;
        if (elapsed < update_interval_ms) return;
        last_update_ms = now_ms;
        if (current == target) return;
        current += rate * elapsed;
        if ((rate >= 0 && current >= target) || (rate < 0 && current <= target)) {
            current = target;
        }
    }

    float level() const { return current; }
    float duty() const { return std::pow(current / 100.0f, 2.8f) * 100.0f; }

private:
    float current = 0;
    float target = 0;
    float rate = 0;
    uint32_t last_update_ms = 0;
};

// Local buttons always act on the first press, independently of HomeKit gestures.
class LedStripButtonRouter {
public:
    bool isDown(size_t index, uint32_t now_ms) const {
        return index < local_led_button_count && buttons[index].down &&
               now_ms - buttons[index].last_seen_ms <= radio_timeout_ms;
    }

    template <typename Toggle>
    void onPacket(const Packet &packet, uint32_t now_ms, Toggle toggle) {
        if (packet.message_type != button_message_type) return;
        for (size_t index = 0; index < local_led_button_count; ++index) {
            const auto &mapping = local_led_buttons[index];
            if (mapping.panel_id != packet.panel_id) continue;
            auto &state = buttons[index];
            if (now_ms - state.last_seen_ms > radio_timeout_ms) state.down = false;
            const bool down = (packet.data[0] | packet.data[1]) & mapping.mask;
            if (down && !state.down) toggle(index);
            state.down = down;
            state.last_seen_ms = now_ms;
        }
    }

private:
    static constexpr uint32_t radio_timeout_ms = 500;
    struct State {
        bool down = false;
        uint32_t last_seen_ms = 0;
    };
    State buttons[local_led_button_count];
};

// Active-low momentary button: one event on a debounced press, no release delay.
class LedStripWiredButton {
public:
    static constexpr uint32_t debounce_ms = 20;

    bool isDown() const { return sampled && stable; }

    void begin(bool pressed, uint32_t now_ms) {
        sampled = stable = pressed;
        changed_ms = now_ms;
    }

    bool update(bool pressed, uint32_t now_ms) {
        if (pressed != sampled) {
            sampled = pressed;
            changed_ms = now_ms;
        }
        if (sampled == stable || now_ms - changed_ms < debounce_ms) return false;
        stable = sampled;
        return stable;
    }

private:
    bool sampled = false;
    bool stable = false;
    uint32_t changed_ms = 0;
};

// Only the press that started the current off fade may change its target.
// A HomeKit command, a later toggle, release, or RF timeout cancels eligibility.
class LedStripOffHold {
public:
    static constexpr uint32_t hold_ms = 800;
    static constexpr uint8_t hold_brightness = 30;
    static constexpr size_t wired_source = local_led_button_count;

    void begin(bool turning_off, size_t source, uint32_t now_ms) {
        pending = turning_off;
        source_index = source;
        pressed_ms = now_ms;
    }

    void cancel() { pending = false; }
    bool isPending() const { return pending; }
    size_t source() const { return source_index; }

    float pendingTarget(float current_level) const {
        return current_level < hold_brightness ? current_level : hold_brightness;
    }

    bool update(bool still_down, uint32_t now_ms) {
        if (!still_down) cancel();
        if (!pending || now_ms - pressed_ms <= hold_ms) return false;
        pending = false;
        return true;
    }

private:
    bool pending = false;
    size_t source_index = wired_source;
    uint32_t pressed_ms = 0;
};

// RGB packet indications override this white idle display in main.cpp.
inline uint8_t stripIndicatorWhite(float level) {
    constexpr uint8_t white_max = 20;
    if (level <= 0) return 0;
    // Show logical brightness so dim levels remain visible on the small RGB LED.
    return static_cast<uint8_t>(std::ceil(level * white_max / 100.0f));
}

}  // namespace firefly
