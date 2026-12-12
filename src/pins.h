#pragma once

#include <stdint.h>

constexpr uint8_t cc1101_cs_pin = 0;
constexpr uint8_t cc1101_gdo0_pin = 21;
constexpr uint8_t cc1101_miso_pin = 5;
constexpr uint8_t cc1101_mosi_pin = 4;
constexpr uint8_t cc1101_sck_pin = 2;

// Initial estimate from SDR captures; assumes a 26 MHz module crystal.
#ifndef FIREFLY_FREQUENCY_HZ
#define FIREFLY_FREQUENCY_HZ 430995000UL
#endif

// Set to -1 to omit the local strip and its HomeKit accessory.
constexpr int8_t led_drive_pin = 1;
constexpr bool led_strip_enabled = led_drive_pin != -1;
// Ignored entirely when led_drive_pin is -1.
constexpr uint8_t toggle_button_pin = 35;
// Other side of the momentary switch; driven low during startup.
constexpr uint8_t toggle_button_gnd_pin = 37;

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

// Onboard RGB indication and startup flashes.
constexpr uint8_t led_brightness = 0x01;
constexpr uint8_t indicator_white_max = 0x80;
constexpr uint8_t startup_flash_count = 10;
constexpr uint32_t startup_flash_ms = 100;
constexpr uint32_t off_flash_period_ms = 3000;
constexpr uint32_t off_flash_duration_ms = 30;
constexpr uint8_t receiver_error_brightness = 0x08;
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
