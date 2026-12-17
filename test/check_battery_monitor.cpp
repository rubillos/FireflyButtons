// clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined \
//   -DFIREFLY_BOARD_HELTEC_V2=1 -Itest/battery_stubs -Isrc \
//   src/battery_monitor.cpp test/check_battery_monitor.cpp -o /tmp/check_battery_monitor
// Repeat with -DFIREFLY_BOARD_LILYGO_LORA32=1, or without a board flag for TinyS3.

#include "battery_logic.h"
#include "battery_monitor.h"
#include "pins.h"

#include <cassert>
#include <cstdio>
#include <limits>

#if FIREFLY_STANDALONE_RECEIVER
#include <Arduino.h>

namespace {
uint32_t simulated_ms = 0;
uint32_t adc_millivolts = 0;
uint32_t adc_reads = 0;
uint32_t pin_mode_calls = 0;
uint32_t digital_write_calls = 0;
uint32_t attenuation_calls = 0;

uint16_t scaledVoltage(uint32_t sample_millivolts) {
    return static_cast<uint16_t>(sample_millivolts * battery_voltage_divider_ratio *
        battery_voltage_calibration + battery_voltage_offset_millivolts + 0.5f);
}

void sampleAfterInterval() {
    simulated_ms += battery_sample_interval_ms;
    pollBatteryMonitor();
}

void sampleConstantFor(uint32_t duration_ms) {
    for (uint32_t elapsed_ms = 0; elapsed_ms < duration_ms;
         elapsed_ms += battery_sample_interval_ms) sampleAfterInterval();
}

void checkCurveAndChargingTrend() {
    assert(firefly::batteryPercent(1000, battery_level_curve) == 0);
    assert(firefly::batteryPercent(5000, battery_level_curve) == 100);
    assert(firefly::batteryPercent(3600, battery_level_curve) == 10);
    assert(firefly::batteryPercent(3725, battery_level_curve) == 30);
    assert(firefly::batteryPercent(4150, battery_level_curve) == 98);

    firefly::BatteryChargeTrend trend(30000, 10, 20, 2, 120000);
    assert(!trend.update(0, 3700));
    assert(!trend.update(29999, 3720));
    assert(!trend.update(30000, 3710));
    assert(trend.update(60000, 3720));
    assert(trend.update(90000, 3724));  // Small noise doesn't clear a confirmed rise.
    assert(trend.update(179999, 3720));
    assert(!trend.update(180000, 3720));  // Finite expiry after the last qualifying rise.

    trend.reset();
    assert(!trend.update(0, 3700));
    assert(!trend.update(30000, 3900));  // A single load/USB voltage jump is insufficient.
    assert(!trend.update(60000, 3900));
    assert(!trend.update(90000, 3909));  // Noise stays below the configured threshold.
    assert(!trend.update(120000, 3900));
    assert(!trend.update(150000, 3910));
    assert(trend.update(180000, 3920));
    assert(!trend.update(210000, 3900));  // A 20mV discharge clears immediately.

    trend.reset();
    const uint32_t near_rollover = std::numeric_limits<uint32_t>::max() - 15000;
    assert(!trend.update(near_rollover, 3700));
    assert(!trend.update(near_rollover + 30000, 3710));
    assert(trend.update(near_rollover + 60000, 3720));
    assert(!trend.update(near_rollover + 90000, 3700));
}
}  // namespace

void pinMode(uint8_t pin, uint8_t mode) {
    ++pin_mode_calls;
    if (pin == battery_adc_pin) {
        assert(mode == INPUT);
    } else {
        if constexpr (battery_enable_pin >= 0) {
            assert(pin == static_cast<uint8_t>(battery_enable_pin) && mode == OUTPUT);
        } else {
            assert(false && "This board has no battery-enable output");
        }
    }
}
void digitalWrite(uint8_t pin, uint8_t value) {
    ++digital_write_calls;
    if constexpr (battery_enable_pin >= 0) {
        assert(pin == static_cast<uint8_t>(battery_enable_pin) && value == LOW);
    } else {
        (void)pin;
        (void)value;
        assert(false && "This board has no battery-enable output");
    }
}
void analogSetPinAttenuation(uint8_t pin, adc_attenuation_t attenuation) {
    ++attenuation_calls;
    assert(pin == battery_adc_pin);
    assert(attenuation == (battery_adc_attenuation_db == 6 ? ADC_6db : ADC_11db));
}
uint32_t analogReadMilliVolts(uint8_t pin) {
    assert(pin == battery_adc_pin);
    ++adc_reads;
    return adc_millivolts;
}
uint32_t millis() { return simulated_ms; }
#endif

int main() {
    beginBatteryMonitor();
    assert(!boardBatteryStatus().valid && !boardBatteryStatus().charging);
#if FIREFLY_STANDALONE_RECEIVER
    checkCurveAndChargingTrend();
#if FIREFLY_BOARD_HELTEC_V2
    static_assert(battery_adc_pin == 13 && battery_enable_pin == 21, "Original Heltec V2 wiring");
    assert(pin_mode_calls == 2 && digital_write_calls == 1);
    adc_millivolts = 1200;  // 3.840V with the 220k/100k divider.
#else
    static_assert(battery_adc_pin == 35 && battery_enable_pin == -1, "LILYGO T3 V1.6.1 wiring");
    assert(pin_mode_calls == 1 && digital_write_calls == 0);
    adc_millivolts = 1920;  // 3.840V with the 100k/100k divider.
#endif
    assert(attenuation_calls == 1 && adc_reads == 0);
    pollBatteryMonitor();
    assert(adc_reads == 1 && boardBatteryStatus().valid);
    assert(boardBatteryStatus().millivolts == 3840);
    assert(boardBatteryStatus().percent == 58 && !boardBatteryStatus().charging);
    pollBatteryMonitor();
    assert(adc_reads == 1);
    simulated_ms += battery_sample_interval_ms - 1;
    pollBatteryMonitor();
    assert(adc_reads == 1);
    ++simulated_ms;
    pollBatteryMonitor();
    assert(adc_reads == 2);
    sampleConstantFor(battery_sample_interval_ms * battery_average_samples);
    const uint32_t previous_voltage = boardBatteryStatus().millivolts;
    adc_millivolts += 16;
    const uint16_t next_voltage = scaledVoltage(adc_millivolts);
    sampleAfterInterval();
    assert(boardBatteryStatus().millivolts > previous_voltage);
    assert(boardBatteryStatus().millivolts < next_voltage);  // Rolling mean damps a single step.
    sampleConstantFor(battery_sample_interval_ms * battery_average_samples);
    assert(boardBatteryStatus().millivolts == next_voltage);

    const uint32_t before_delayed_poll = adc_reads;
    simulated_ms += 5000;
    pollBatteryMonitor();
    assert(adc_reads == before_delayed_poll + 1);  // Never catch up with blocking ADC bursts.

    adc_millivolts = 0;
    sampleAfterInterval();
    assert(!boardBatteryStatus().valid && !boardBatteryStatus().charging);
    assert(boardBatteryStatus().millivolts == 0 && boardBatteryStatus().percent == 0);
    adc_millivolts = 5000;
    sampleAfterInterval();
    assert(!boardBatteryStatus().valid);  // Ignore out-of-range measurements rather than show >100%.
    adc_millivolts = static_cast<uint32_t>(3800 / battery_voltage_divider_ratio + 0.5f);
    sampleAfterInterval();
    assert(boardBatteryStatus().valid);
    assert(boardBatteryStatus().millivolts == scaledVoltage(adc_millivolts));

    // Exercise the actual monitor's charging flag with regularly serviced ADC
    // samples. It remains false for one voltage step, then confirms sustained rise.
    beginBatteryMonitor();
    pollBatteryMonitor();
    sampleConstantFor(battery_charge_trend_window_ms);
    assert(!boardBatteryStatus().charging);
    adc_millivolts += 16;
    sampleConstantFor(battery_charge_trend_window_ms);
    assert(!boardBatteryStatus().charging);
    adc_millivolts += 16;
    sampleConstantFor(battery_charge_trend_window_ms);
    assert(boardBatteryStatus().charging);
    adc_millivolts = 0;
    sampleAfterInterval();
    assert(!boardBatteryStatus().valid && !boardBatteryStatus().charging);

    simulated_ms = std::numeric_limits<uint32_t>::max() - battery_sample_interval_ms / 2;
    adc_millivolts = static_cast<uint32_t>(3500 / battery_voltage_divider_ratio + 0.5f);
    beginBatteryMonitor();
    const uint32_t before_rollover = adc_reads;
    pollBatteryMonitor();
    sampleAfterInterval();
    assert(adc_reads == before_rollover + 2 && boardBatteryStatus().valid);
    assert(boardBatteryStatus().percent < battery_low_percent);
#else
    // TinyS3 has no Arduino/ADC dependency or hardware calls in this component.
    pollBatteryMonitor();
    assert(!boardBatteryStatus().valid && !boardBatteryStatus().charging);
#endif
    std::puts("Battery monitor voltage/filter/charging-trend regression passed");
}
