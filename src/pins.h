#pragma once

#include <stdint.h>

#include "battery_logic.h"

#ifndef FIREFLY_BOARD_HELTEC_V2
#define FIREFLY_BOARD_HELTEC_V2 0
#endif
#ifndef FIREFLY_BOARD_LILYGO_LORA32
#define FIREFLY_BOARD_LILYGO_LORA32 0
#endif
static_assert(FIREFLY_BOARD_HELTEC_V2 == 0 || FIREFLY_BOARD_HELTEC_V2 == 1,
              "Unsupported board selection");
static_assert(FIREFLY_BOARD_LILYGO_LORA32 == 0 || FIREFLY_BOARD_LILYGO_LORA32 == 1,
              "Unsupported board selection");
static_assert(!(FIREFLY_BOARD_HELTEC_V2 && FIREFLY_BOARD_LILYGO_LORA32),
              "Select only one receiver board");
#define FIREFLY_STANDALONE_RECEIVER (FIREFLY_BOARD_HELTEC_V2 || FIREFLY_BOARD_LILYGO_LORA32)

#if FIREFLY_STANDALONE_RECEIVER
constexpr char receiver_name[] = "SX1278";
constexpr uint8_t sx1278_cs_pin = 18;
constexpr uint8_t sx1278_dio0_pin = 26;
constexpr uint8_t sx1278_miso_pin = 19;
constexpr uint8_t sx1278_mosi_pin = 27;
constexpr uint8_t sx1278_sck_pin = 5;

constexpr uint8_t onboard_led_pin = 25;
constexpr uint16_t indicator_pwm_frequency = 5000;
constexpr uint8_t indicator_pwm_channel = 0;
constexpr uint8_t indicator_pwm_resolution_bits = 8;
// Distinct channels for independently configured indicator and strip PWM.
constexpr uint8_t strip_pwm_channel = 2;
constexpr uint8_t strip_pwm_resolution_bits = 11;
// Make RGB level 0x01 visible on the single-color LED; zero remains off.
constexpr uint8_t monochrome_indicator_min = 32;
constexpr uint8_t oled_address = 0x3C;
constexpr uint32_t display_update_interval_ms = 100;
constexpr uint16_t display_i2c_timeout_ms = 10;

#if FIREFLY_BOARD_HELTEC_V2
constexpr char board_name[] = "Heltec WiFi LoRa 32 V2";
constexpr uint8_t sx1278_reset_pin = 14;
constexpr uint8_t oled_sda_pin = 4;
constexpr uint8_t oled_scl_pin = 15;
constexpr int8_t oled_reset_pin = 16;
constexpr int8_t oled_power_pin = 21;
// Original Heltec V2: 220k/100k divider. GPIO21 LOW also enables it.
// V2.1 moved this ADC signal to GPIO37; this target is the user's V2.
constexpr uint8_t battery_adc_pin = 13;
constexpr int8_t battery_enable_pin = 21;
constexpr float battery_voltage_divider_ratio = 3.2f;
constexpr uint8_t battery_adc_attenuation_db = 6;
// GPIO32/33 are occupied by the onboard 32.768 kHz crystal.
constexpr int8_t led_drive_pin = 22;
constexpr uint8_t toggle_button_pin = 23;
#else
// LILYGO T3 V1.6.1 / LoRa32 V2.1_1.6, 433 MHz SX1278 version.
constexpr char board_name[] = "LILYGO LoRa32 T3 V1.6.1";
constexpr uint8_t sx1278_reset_pin = 23;
constexpr uint8_t oled_sda_pin = 21;
constexpr uint8_t oled_scl_pin = 22;
// The OLED is always powered and has no GPIO reset on this revision.
// Do not use the installed Arduino variant's stale OLED_RST=16 definition.
constexpr int8_t oled_reset_pin = -1;
constexpr int8_t oled_power_pin = -1;
// T3 V1.6.1: always-connected 100k/100k battery divider.
constexpr uint8_t battery_adc_pin = 35;
constexpr int8_t battery_enable_pin = -1;
constexpr float battery_voltage_divider_ratio = 2.0f;
constexpr uint8_t battery_adc_attenuation_db = 11;
// These header pins also reach SD DAT1/CS: keep the SD slot empty.
// GPIO16/17 are internal flash signals on the ESP32-PICO-D4 revision.
constexpr int8_t led_drive_pin = 4;
constexpr uint8_t toggle_button_pin = 13;
#endif
// -1 means the switch connects to a physical GND pin, not a GPIO output.
constexpr int8_t toggle_button_gnd_pin = -1;

// Local receiver battery, independent of the tentative RF keypad battery data.
// Tune calibration against a meter on the attached single Li-ion/LiPo cell.
constexpr float battery_voltage_calibration = 1.0f;
constexpr int16_t battery_voltage_offset_millivolts = 0;
constexpr uint32_t battery_sample_interval_ms = 125;
constexpr uint8_t battery_average_samples = 8;
constexpr uint16_t battery_min_valid_millivolts = 2000;
constexpr uint16_t battery_max_valid_millivolts = 4500;
// Display 0% at/below 3.2 V, 50% at 3.7 V, and 100% at/above 4.0 V.
constexpr firefly::BatteryLevelPoint battery_level_curve[] = {
    {3200, 0}, {3500, 5}, {3600, 10}, {3700, 50},
    {3850, 60}, {3950, 80}, {4000, 100},
};
constexpr uint8_t battery_low_percent = 10;
constexpr uint32_t battery_blink_interval_ms = 500;
constexpr bool battery_voltage_display_enabled = false;
// No onboard charger-status input exists. This no-wire estimate reacts to
// rapid voltage steps and sustained rise; load changes can imitate charging.
constexpr uint32_t battery_charge_fast_window_ms = 2000;
constexpr uint16_t battery_charge_fast_rise_millivolts = 50;
constexpr uint16_t battery_charge_fast_fall_millivolts = 50;
constexpr size_t battery_charge_fast_samples =
    (battery_charge_fast_window_ms + battery_sample_interval_ms - 1) / battery_sample_interval_ms + 1;
constexpr uint32_t battery_charge_trend_window_ms = 30000;
constexpr uint16_t battery_charge_rise_millivolts = 10;
constexpr uint16_t battery_charge_fall_millivolts = 20;
constexpr uint8_t battery_charge_rising_windows = 2;
constexpr uint32_t battery_charge_expire_ms = 120000;

static_assert(battery_sample_interval_ms > 0 && battery_average_samples > 0,
              "Invalid battery sampling settings");
static_assert(battery_adc_attenuation_db == 6 || battery_adc_attenuation_db == 11,
              "Battery ADC attenuation must be 6 or 11 dB");
static_assert(battery_voltage_divider_ratio > 0 && battery_voltage_calibration > 0,
              "Invalid battery voltage calibration");
static_assert(battery_min_valid_millivolts < battery_max_valid_millivolts,
              "Invalid battery valid voltage range");
static_assert(battery_low_percent <= 100 && battery_blink_interval_ms > 0,
              "Invalid battery warning settings");
static_assert(battery_charge_fast_window_ms >= battery_sample_interval_ms &&
              battery_charge_fast_window_ms < battery_charge_trend_window_ms &&
              battery_charge_fast_rise_millivolts > 0 && battery_charge_fast_fall_millivolts > 0,
              "Invalid battery fast charging estimate settings");
static_assert(battery_charge_trend_window_ms > 0 && battery_charge_rise_millivolts > 0 &&
              battery_charge_fall_millivolts > 0 &&
              battery_charge_rising_windows >= 2 &&
              battery_charge_expire_ms > battery_charge_trend_window_ms,
              "Invalid battery charging estimate settings");
constexpr bool validBatteryLevelCurve() {
    for (size_t point_index = 1;
         point_index < sizeof(battery_level_curve) / sizeof(battery_level_curve[0]); ++point_index) {
        if (battery_level_curve[point_index].millivolts <= battery_level_curve[point_index - 1].millivolts ||
            battery_level_curve[point_index].percent < battery_level_curve[point_index - 1].percent ||
            battery_level_curve[point_index].percent > 100) return false;
    }
    return battery_level_curve[0].percent <= 100;
}
static_assert(validBatteryLevelCurve(), "Battery curve must be ordered by voltage and level");
#else
constexpr char board_name[] = "TinyS3";
constexpr char receiver_name[] = "CC1101";
constexpr uint8_t cc1101_cs_pin = 0;
constexpr uint8_t cc1101_gdo0_pin = 21;
constexpr uint8_t cc1101_miso_pin = 5;
constexpr uint8_t cc1101_mosi_pin = 4;
constexpr uint8_t cc1101_sck_pin = 2;

// Set to -1 to omit the local strip and its HomeKit accessory.
constexpr int8_t led_drive_pin = 1;
// Ignored entirely when led_drive_pin is -1.
constexpr uint8_t toggle_button_pin = 35;
// Other side of the momentary switch; driven low during startup.
constexpr int8_t toggle_button_gnd_pin = 37;
#endif
constexpr bool led_strip_enabled = led_drive_pin != -1;

// Initial estimate from SDR captures, live-validated with the CC1101.
#ifndef FIREFLY_FREQUENCY_HZ
#define FIREFLY_FREQUENCY_HZ 430995000UL
#endif

// Full-scale on/off fade times and duration of HomeKit brightness changes.
constexpr uint32_t fade_up_ms = 500;
constexpr uint32_t fade_down_ms = 2000;
constexpr uint32_t fade_brightness_ms = 300;

constexpr uint16_t strip_pwm_frequency = 20000;
constexpr uint32_t strip_update_interval_ms = 10;
constexpr float strip_gamma = 2.8f;
constexpr uint32_t wired_button_debounce_ms = 20;
constexpr uint32_t off_hold_ms = 800;
constexpr uint8_t off_hold_brightness = 50;

// Shared RF continuity timeout and extended HomeKit gesture timing.
constexpr uint32_t radio_timeout_ms = 500;
constexpr uint32_t double_press_ms = 350;

// HomeSpan WiFi retry intervals in seconds; allow ongoing connections to finish.
constexpr uint32_t wifi_retry_min_seconds = 20;
constexpr uint32_t wifi_retry_max_seconds = 60;
constexpr uint8_t wifi_retry_steps = 3;
// Arduino WiFi power uses quarter-dBm units: 60 = 15 dBm.
// 15 dBm restored WiFi connection on this USB-powered TinyS3 (2026-12-12).
constexpr int8_t wifi_tx_power_quarter_dbm = 60;

// Onboard indication and startup flashes (single-color on standalone boards).
constexpr uint8_t led_brightness = FIREFLY_STANDALONE_RECEIVER ? 0xFF : 0x01;
constexpr uint8_t indicator_white_max = FIREFLY_STANDALONE_RECEIVER ? 0xFF : 0x80;
constexpr uint8_t startup_flash_count = 10;
constexpr uint32_t startup_flash_ms = 100;
constexpr uint32_t off_flash_period_ms = 3000;
// Disable the normal idle heartbeat on Heltec/LILYGO; keep TinyS3's flash.
constexpr uint32_t off_flash_duration_ms = FIREFLY_STANDALONE_RECEIVER ? 0 : 30;
constexpr uint8_t receiver_error_brightness = FIREFLY_STANDALONE_RECEIVER ? 0xFF : 0x08;
constexpr uint32_t receiver_error_flash_period_ms = 1000;
constexpr uint32_t receiver_error_flash_duration_ms = 30;

constexpr uint32_t receiver_retry_ms = 3000;
constexpr uint32_t status_interval_ms = 10000;

static_assert(fade_up_ms > 0 && fade_down_ms > 0 && fade_brightness_ms > 0,
              "Fade durations must be positive");
static_assert(wifi_retry_min_seconds > 0 && wifi_retry_max_seconds > wifi_retry_min_seconds &&
              wifi_retry_steps > 0,
              "Invalid WiFi retry timing");
static_assert(wifi_tx_power_quarter_dbm >= -4 && wifi_tx_power_quarter_dbm <= 84,
              "Invalid WiFi transmit power");
static_assert(strip_pwm_frequency > 0 && strip_gamma > 0 && off_hold_brightness <= 100,
              "Invalid strip PWM, gamma, or hold brightness");
static_assert(off_flash_period_ms > 0 && off_flash_duration_ms <= off_flash_period_ms,
              "Invalid off heartbeat timing");
static_assert(receiver_error_flash_period_ms > 0 &&
              receiver_error_flash_duration_ms <= receiver_error_flash_period_ms,
              "Invalid receiver error heartbeat timing");
