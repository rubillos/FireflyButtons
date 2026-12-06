#pragma once

#include "firefly_packet.h"
#include "panel_button_map.h"
#include "pins.h"

namespace firefly {

// These values match HomeKit ProgrammableSwitchEvent.
enum class SwitchEvent : uint8_t { single_press = 0, double_press = 1, long_press = 2 };

class ButtonGesture {
public:
    static constexpr uint32_t double_press_ms = ::double_press_ms;
    static constexpr uint32_t radio_timeout_ms = ::radio_timeout_ms;

    template <typename Emit>
    void tick(uint32_t now_ms, Emit emit) {
        if (down && now_ms - last_seen_ms > radio_timeout_ms) {
            down = false;
            second_press = false;
            long_sent = false;
        }
        // Pause the first tap's timer while a candidate second press is down.
        if (pending_single && !second_press && now_ms - released_ms >= double_press_ms) {
            flushSingle(emit);
        }
    }

    template <typename Emit>
    void update(bool pressed, bool held, bool short_release, bool long_release,
                uint32_t now_ms, Emit emit) {
        tick(now_ms, emit);
        last_seen_ms = now_ms;
        if constexpr (!homekit_extended_presses) {
            if (pressed || held) {
                if (!down) emit(SwitchEvent::single_press);
                down = true;
            } else {
                down = false;
            }
            return;
        }
        if (pressed || held) {
            if (!down) {
                down = true;
                second_press = pending_single;
                long_sent = false;
            }
            if (held && !long_sent) {
                // A tap followed by a hold is two gestures, not a double tap.
                flushSingle(emit);
                second_press = false;
                emit(SwitchEvent::long_press);
                long_sent = true;
            }
        } else if (short_release || long_release) {
            // Repeated release frames must not produce additional events.
            if (!down) return;
            if (long_release) {
                flushSingle(emit);
                if (!long_sent) emit(SwitchEvent::long_press);
            } else if (!long_sent) {
                if (second_press) {
                    pending_single = false;
                    emit(SwitchEvent::double_press);
                } else {
                    pending_single = true;
                    released_ms = now_ms;
                }
            }
            down = false;
            second_press = false;
            long_sent = false;
        } else {
            // Another button's packet can show this button is no longer down.
            // Do not invent a release event when the explicit release was lost.
            down = false;
            second_press = false;
            long_sent = false;
        }
    }

private:
    template <typename Emit>
    void flushSingle(Emit emit) {
        if (pending_single) {
            pending_single = false;
            emit(SwitchEvent::single_press);
        }
    }

    bool down = false;
    bool second_press = false;
    bool long_sent = false;
    bool pending_single = false;
    uint32_t released_ms = 0;
    uint32_t last_seen_ms = 0;
};

class HomeKitButtonRouter {
public:
    template <typename Emit>
    void onPacket(const Packet &packet, uint32_t now_ms, Emit emit) {
        if (packet.message_type != button_message_type) return;
        for (size_t index = 0; index < homekit_button_count; ++index) {
            const auto &mapping = homekit_buttons[index];
            if (packet.panel_id != mapping.panel_id) continue;
            buttons[index].update(
                packet.data[0] & mapping.mask, packet.data[1] & mapping.mask,
                packet.data[2] & mapping.mask, packet.data[3] & mapping.mask,
                now_ms, [&, index](SwitchEvent event) { emit(index, event); });
        }
    }

    template <typename Emit>
    void tick(uint32_t now_ms, Emit emit) {
        for (size_t index = 0; index < homekit_button_count; ++index) {
            buttons[index].tick(now_ms, [&, index](SwitchEvent event) { emit(index, event); });
        }
    }

private:
    ButtonGesture buttons[homekit_button_count];
};

}  // namespace firefly
