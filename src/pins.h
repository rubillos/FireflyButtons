#pragma once

#include <stdint.h>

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
// These header pins also reach SD DAT1/CS: keep the SD slot empty.
// GPIO16/17 are internal flash signals on the ESP32-PICO-D4 revision.
constexpr int8_t led_drive_pin = 4;
constexpr uint8_t toggle_button_pin = 13;
#endif
// -1 means the switch connects to a physical GND pin, not a GPIO output.
constexpr int8_t toggle_button_gnd_pin = -1;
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
constexpr uint32_t off_flash_duration_ms = 30;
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
