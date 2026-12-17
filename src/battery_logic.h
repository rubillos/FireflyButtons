#pragma once

#include <stddef.h>
#include <stdint.h>

namespace firefly {

struct BatteryLevelPoint {
    uint16_t millivolts;
    uint8_t percent;
};

// A voltage-only estimate for a single Li-ion/LiPo cell, interpolated between
// user-configurable points. This is not a coulomb-counting fuel gauge.
template <size_t point_count>
uint8_t batteryPercent(uint16_t millivolts,
                       const BatteryLevelPoint (&curve)[point_count]) {
    static_assert(point_count >= 2, "Battery curve needs at least two points");
    if (millivolts <= curve[0].millivolts) return curve[0].percent;
    for (size_t point_index = 1; point_index < point_count; ++point_index) {
        if (millivolts > curve[point_index].millivolts) continue;
        const BatteryLevelPoint &lower = curve[point_index - 1];
        const BatteryLevelPoint &upper = curve[point_index];
        const uint32_t voltage_span = upper.millivolts - lower.millivolts;
        const uint32_t level_span = upper.percent - lower.percent;
        return static_cast<uint8_t>(lower.percent +
            ((millivolts - lower.millivolts) * level_span + voltage_span / 2) / voltage_span);
    }
    return curve[point_count - 1].percent;
}

// Both boards expose voltage but do not route charger status to an ESP32 pin.
// Require consecutive rising windows before displaying a charging estimate.
// Averaging/load changes can still imitate a trend; flat voltage eventually
// clears an estimate, including when charging reaches its voltage plateau.
class BatteryChargeTrend {
public:
    BatteryChargeTrend(uint32_t window_ms, uint16_t rise_millivolts,
                      uint16_t fall_millivolts, uint8_t required_windows, uint32_t expire_ms)
        : window_ms(window_ms), rise_millivolts(rise_millivolts),
          fall_millivolts(fall_millivolts),
          required_windows(required_windows), expire_ms(expire_ms) {}

    void reset() {
        has_baseline = false;
        charging = false;
        rising_windows = 0;
    }

    bool update(uint32_t now_ms, uint16_t millivolts) {
        if (!has_baseline) {
            has_baseline = true;
            baseline_ms = now_ms;
            baseline_millivolts = millivolts;
            return false;
        }
        if (charging && now_ms - last_rise_ms >= expire_ms) charging = false;
        if (now_ms - baseline_ms < window_ms) return charging;

        const int32_t change = static_cast<int32_t>(millivolts) - baseline_millivolts;
        baseline_ms = now_ms;
        baseline_millivolts = millivolts;
        if (change >= rise_millivolts) {
            if (rising_windows < required_windows) ++rising_windows;
            last_rise_ms = now_ms;
            if (rising_windows >= required_windows) charging = true;
        } else {
            rising_windows = 0;
            if (change <= -static_cast<int32_t>(fall_millivolts)) charging = false;
        }
        return charging;
    }

private:
    const uint32_t window_ms;
    const uint16_t rise_millivolts;
    const uint16_t fall_millivolts;
    const uint8_t required_windows;
    const uint32_t expire_ms;
    bool has_baseline = false;
    bool charging = false;
    uint8_t rising_windows = 0;
    uint16_t baseline_millivolts = 0;
    uint32_t baseline_ms = 0;
    uint32_t last_rise_ms = 0;
};

}  // namespace firefly
