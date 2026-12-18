#include "battery_monitor.h"

#include "pins.h"

#if FIREFLY_STANDALONE_RECEIVER
#include <Arduino.h>
#endif

namespace {
firefly::BatteryStatus battery_status;

#if FIREFLY_STANDALONE_RECEIVER
uint16_t voltage_samples[battery_average_samples] = {};
uint32_t voltage_sum = 0;
uint8_t sample_count = 0;
uint8_t sample_index = 0;
uint32_t last_sample_ms = 0;
firefly::BatteryChargeTrend<battery_charge_fast_samples> charge_trend(battery_charge_trend_window_ms,
    battery_charge_rise_millivolts, battery_charge_fall_millivolts,
    battery_charge_rising_windows, battery_charge_expire_ms, battery_charge_fast_window_ms,
    battery_charge_fast_rise_millivolts, battery_charge_fast_fall_millivolts);

void resetVoltageAverage() {
    voltage_sum = 0;
    sample_count = 0;
    sample_index = 0;
}

void invalidateBattery() {
    battery_status = {};
    resetVoltageAverage();
    charge_trend.reset();
}
#endif
}  // namespace

void beginBatteryMonitor() {
    battery_status = {};
#if FIREFLY_STANDALONE_RECEIVER
    invalidateBattery();
    if constexpr (battery_enable_pin >= 0) {
        pinMode(battery_enable_pin, OUTPUT);
        digitalWrite(battery_enable_pin, LOW);
    }
    pinMode(battery_adc_pin, INPUT);
    analogSetPinAttenuation(battery_adc_pin,
        battery_adc_attenuation_db == 6 ? ADC_6db : ADC_11db);
    // The first regular poll takes a sample without adding a startup delay.
    last_sample_ms = millis() - battery_sample_interval_ms;
#endif
}

void pollBatteryMonitor() {
#if FIREFLY_STANDALONE_RECEIVER
    const uint32_t now_ms = millis();
    if (now_ms - last_sample_ms < battery_sample_interval_ms) return;
    // Resume from a fresh measurement after a gap, rather than smoothing old
    // values into an artificial rapid ramp when sampling starts again.
    if (now_ms - last_sample_ms > battery_charge_fast_window_ms) resetVoltageAverage();
    last_sample_ms = now_ms;
    // Exactly one calibrated ADC conversion per interval. Never catch up with
    // a blocking burst after a delayed loop or during display transfers.
    const uint32_t adc_millivolts = analogReadMilliVolts(battery_adc_pin);
    const float scaled_millivolts = adc_millivolts * battery_voltage_divider_ratio *
        battery_voltage_calibration + battery_voltage_offset_millivolts;
    if (scaled_millivolts < battery_min_valid_millivolts ||
        scaled_millivolts > battery_max_valid_millivolts) {
        invalidateBattery();
        return;
    }
    const uint16_t voltage_millivolts = static_cast<uint16_t>(scaled_millivolts + 0.5f);
    if (sample_count == battery_average_samples) {
        voltage_sum -= voltage_samples[sample_index];
    } else {
        ++sample_count;
    }
    voltage_samples[sample_index] = voltage_millivolts;
    voltage_sum += voltage_millivolts;
    sample_index = (sample_index + 1) % battery_average_samples;
    battery_status.valid = true;
    battery_status.millivolts = static_cast<uint16_t>((voltage_sum + sample_count / 2) / sample_count);
    battery_status.percent = firefly::batteryPercent(battery_status.millivolts, battery_level_curve);
    battery_status.charging = charge_trend.update(now_ms, battery_status.millivolts);
#endif
}

const firefly::BatteryStatus &boardBatteryStatus() {
    return battery_status;
}
