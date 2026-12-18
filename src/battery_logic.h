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
// A rapid voltage step changes the estimate immediately; smaller sustained
// rises use the slower trend detector. Load changes can imitate either event.
// Flat voltage eventually clears an estimate, including at a charge plateau.
template <size_t fast_sample_count>
class BatteryChargeTrend {
public:
    BatteryChargeTrend(uint32_t window_ms, uint16_t rise_millivolts,
                      uint16_t fall_millivolts, uint8_t required_windows, uint32_t expire_ms,
                      uint32_t fast_window_ms, uint16_t fast_rise_millivolts,
                      uint16_t fast_fall_millivolts)
        : window_ms(window_ms), rise_millivolts(rise_millivolts),
          fall_millivolts(fall_millivolts),
          required_windows(required_windows), expire_ms(expire_ms),
          fast_window_ms(fast_window_ms), fast_rise_millivolts(fast_rise_millivolts),
          fast_fall_millivolts(fast_fall_millivolts) {
        static_assert(fast_sample_count >= 2, "Fast battery trend needs at least two samples");
    }

    void reset() {
        has_baseline = false;
        charging = false;
        rising_windows = 0;
        fast_head = 0;
        fast_count = 0;
    }

    bool update(uint32_t now_ms, uint16_t millivolts) {
        if (!has_baseline) {
            rebase(now_ms, millivolts);
            return false;
        }
        // A rolling timestamped history catches steps across arbitrary time
        // boundaries. Only endpoints still inside the fast window qualify.
        while (fast_count > 0 && now_ms - fast_samples[fast_head].timestamp_ms > fast_window_ms) {
            fast_head = (fast_head + 1) % fast_sample_count;
            --fast_count;
        }
        int8_t fast_change = 0;
        for (size_t sample_offset = 0; sample_offset < fast_count; ++sample_offset) {
            const FastSample &sample = fast_samples[(fast_head + sample_offset) % fast_sample_count];
            const int32_t change = static_cast<int32_t>(millivolts) - sample.millivolts;
            // If both directions qualify after an oscillation, the most recent
            // qualifying endpoint describes the latest direction of travel.
            if (change >= fast_rise_millivolts) fast_change = 1;
            else if (change <= -static_cast<int32_t>(fast_fall_millivolts)) fast_change = -1;
        }
        if (fast_change != 0) {
            charging = fast_change > 0;
            if (charging) last_rise_ms = now_ms;
            rebase(now_ms, millivolts);
            return charging;
        }
        if (fast_count == fast_sample_count) {
            fast_head = (fast_head + 1) % fast_sample_count;
            --fast_count;
        }
        fast_samples[(fast_head + fast_count) % fast_sample_count] = {now_ms, millivolts};
        ++fast_count;
        if (charging && now_ms - last_rise_ms >= expire_ms) {
            charging = false;
            rebase(now_ms, millivolts);
            return false;
        }
        if (now_ms - baseline_ms < window_ms) return charging;

        const bool was_charging = charging;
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
        if (charging != was_charging) rebase(now_ms, millivolts);
        return charging;
    }

private:
    struct FastSample {
        uint32_t timestamp_ms;
        uint16_t millivolts;
    };

    void rebase(uint32_t now_ms, uint16_t millivolts) {
        has_baseline = true;
        baseline_ms = now_ms;
        baseline_millivolts = millivolts;
        rising_windows = 0;
        fast_head = 0;
        fast_count = 1;
        fast_samples[0] = {now_ms, millivolts};
    }

    const uint32_t window_ms;
    const uint16_t rise_millivolts;
    const uint16_t fall_millivolts;
    const uint8_t required_windows;
    const uint32_t expire_ms;
    const uint32_t fast_window_ms;
    const uint16_t fast_rise_millivolts;
    const uint16_t fast_fall_millivolts;
    bool has_baseline = false;
    bool charging = false;
    uint8_t rising_windows = 0;
    uint16_t baseline_millivolts = 0;
    uint32_t baseline_ms = 0;
    uint32_t last_rise_ms = 0;
    FastSample fast_samples[fast_sample_count] = {};
    size_t fast_head = 0;
    size_t fast_count = 0;
};

}  // namespace firefly
