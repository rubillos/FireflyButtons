#pragma once

#include <stdint.h>

#include "battery_monitor.h"

namespace firefly {

// Packet text ends at y=52; this footer occupies the bottom seven pixels.
constexpr uint8_t battery_icon_left = 110;
constexpr uint8_t battery_icon_top = 57;
constexpr uint8_t battery_icon_fill_width = 12;
constexpr uint8_t battery_bolt_left = 98;

struct BatteryDisplayState {
    bool visible = false;
    uint8_t fill_columns = 0;
    bool charging = false;
    // Zero hides the voltage when no valid measurement is available.
    uint16_t centivolts = 0;

    bool operator==(const BatteryDisplayState &other) const {
        return visible == other.visible && fill_columns == other.fill_columns &&
               charging == other.charging && centivolts == other.centivolts;
    }
};

inline BatteryDisplayState batteryDisplayState(const BatteryStatus &battery, uint32_t now_ms,
                                               uint8_t low_percent, uint32_t blink_interval_ms) {
    BatteryDisplayState state;
    if (!battery.valid) return state;
    // Keep the voltage readable during the low-battery icon's dark phase.
    state.centivolts = (static_cast<uint32_t>(battery.millivolts) + 5) / 10;
    state.visible = battery.percent >= low_percent || blink_interval_ms == 0 ||
                    (now_ms / blink_interval_ms) % 2 == 0;
    if (!state.visible) return state;
    const uint8_t percent = battery.percent > 100 ? 100 : battery.percent;
    state.fill_columns = (static_cast<uint16_t>(percent) * battery_icon_fill_width + 50) / 100;
    if (percent > 0 && state.fill_columns == 0) state.fill_columns = 1;
    state.charging = battery.charging;
    return state;
}

inline void drawBatteryIcon(uint8_t *framebuffer, const BatteryDisplayState &state) {
    if (!state.visible) return;
    // SSD1306 128x64 framebuffer: eight vertical pixels per byte. Drawing into
    // the existing buffer keeps the usual incremental I2C transfer intact.
    const auto pixel = [framebuffer](uint8_t position_x, uint8_t position_y) {
        framebuffer[position_x + (position_y / 8) * 128] |= 1U << (position_y % 8);
    };
    for (uint8_t column = 0; column < 16; ++column) {
        pixel(battery_icon_left + column, battery_icon_top);
        pixel(battery_icon_left + column, battery_icon_top + 6);
    }
    for (uint8_t row = 1; row < 6; ++row) {
        pixel(battery_icon_left, battery_icon_top + row);
        pixel(battery_icon_left + 15, battery_icon_top + row);
    }
    for (uint8_t row = 2; row < 5; ++row) {
        pixel(126, battery_icon_top + row);
        pixel(127, battery_icon_top + row);
        for (uint8_t column = 0; column < state.fill_columns; ++column) {
            pixel(battery_icon_left + 2 + column, battery_icon_top + row);
        }
    }
    if (state.charging) {
        // A small horizontal lightning bolt beside the battery.
        constexpr uint16_t bolt_rows[] = {
            0b0000011000, 0b0001110000, 0b1111111111,
            0b0000111000, 0b0001100000,
        };
        for (uint8_t row = 0; row < 5; ++row) {
            for (uint8_t column = 0; column < 10; ++column) {
                if (bolt_rows[row] & (1U << (9 - column))) {
                    pixel(battery_bolt_left + column, 58 + row);
                }
            }
        }
    }
}

}  // namespace firefly
