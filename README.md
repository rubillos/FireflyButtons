# Firefly Buttons

Receive the unused buttons on an RV's wireless Firefly/Spyder keypads, with an optional locally driven LED strip. Supported receivers are a TinyS3 with an external CC1101, a **433–510 MHz Heltec WiFi LoRa 32 V2**, and a **433 MHz LILYGO LoRa32 T3 V1.6.1 / V2.1_1.6**. The latter two use their built-in SX1278 and run as standalone receivers with an OLED and local controls; TinyS3 exposes selected buttons through HomeSpan. With the supplied configuration, kitchen button 6 and sofa button 3 toggle the Upper Accent LED strip on the first received press. On TinyS3, sofa buttons 5 and 6 send HomeKit events for shade up/down; double and long HomeKit presses can be enabled at compile time.

This project started with a **2020 Thor Miramar 32.2**, a Firefly Gas Multiplex System V6, and battery-powered Spyder SSP-17 RF keypads identified as **BSSPZZFP4**. Blank spaces on these keypads have physical switches underneath and transmit messages when pressed. Your RV may have different panel IDs, blank positions, or a different radio protocol; discover those before configuring actions.

The radio receives RF only and does not transmit Firefly commands. All three boards drive the LED strip through an external MOSFET. TinyS3 also exposes its power and brightness in Apple Home, where shade actions are assigned to the existing shade module. The Heltec and LILYGO builds create no HomeKit devices, do not start HomeSpan or Wi-Fi, and need no pairing. Original keypad functions continue to be handled by the RV's existing system. All HomeKit and Wi-Fi setup sections below apply to TinyS3 only.

## Original panels and proposed updates

These are the project's original panel photos alongside updated **design mockups**. The updates show added labels and revised icons, rather than photos of installed replacement labels. Label artwork alone does not implement a function.

### Kitchen

The original has a blank at the right of the third row. The mockup adds UPPER ACCENT there.

| Original panel | Updated label mockup |
| --- | --- |
| ![Original kitchen keypad with a blank third-row right position](graphics/kitchen-keypad-original.png) | ![Kitchen keypad mockup with Upper Accent added](graphics/kitchen-keypad-latest-mockup.png) |

### Sofa

The original has blanks at the left of the second row and both positions of the third row. The mockup adds UPPER ACCENT, SHADE UP, and SHADE DOWN, and redraws the existing BUNK icons to depict the drop-down cab bunk.

| Original panel | Updated label mockup |
| --- | --- |
| ![Original sofa keypad with three blank positions](graphics/sofa-keypad-original.png) | ![Sofa keypad mockup with Upper Accent and windshield shade labels](graphics/sofa-keypad-latest-mockup.png) |

The TinyS3 firmware exposes only two HomeKit buttons: sofa button 5 (HomeKit button 1) and sofa button 6 (HomeKit button 2). Kitchen button 6 and sofa button 3 operate the local strip on every supported board and are not exposed as HomeKit buttons. On TinyS3, a separate Upper Accent light accessory sits alongside Firefly Buttons under Firefly Bridge. The existing BUNK controls are not mapped to HomeKit. Physical positions must be checked against received messages; the firmware's button numbers are capture labels, not a documented row/column standard.

## 1. Identify your keypads and available buttons

1. Photograph each panel and record its location, model, and rear sticker. Keep each panel's observations separate. This project's stickers are `THOR,SW3-TG1/8702003,KITCHEN` and `THOR,SW4-TG6/8702517,SOFA`; these sticker codes are not the RF panel IDs.
2. Draw a two-column, four-row grid for each panel, viewed from the front. Record existing functions and candidate blank positions.
3. Check each candidate blank against the RV's original controls. A blank label alone does not establish that the RV ignores its command. Check taps and holds before assigning a second function.
4. Confirm that your hardware uses the compatible RF format. A similar-looking keypad is not sufficient evidence. The supplied receiver is a useful first test because it logs valid messages from unknown panel IDs without needing them configured first.

Use a worksheet like this and fill in the actual received values:

| Panel/location | Physical row/side | Original function or blank | RF panel ID | Press mask | Desired action |
| --- | --- | --- | --- | --- | --- |
| Your panel | Row 1, left | … | … | … | … |

## 2. Assemble the receiver

Choose one of these receiver setups. All share the RF decoder and local strip behavior. TinyS3 adds HomeKit services; Heltec and LILYGO add the packet display and run without HomeSpan.

### TinyS3 with external CC1101

You need an Unexpected Maker TinyS3, a CC1101 module suitable for the 433 MHz band with a 26 MHz crystal and suitable antenna, a USB data cable, and wiring. The existing CC1101 radio configuration has received CRC-valid packets from both project panels.

Use **3.3 V power and logic**. Match signals to your module's markings; header order varies between modules.

| CC1101 signal | TinyS3 connection in `src/pins.h` |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| CSN / CS | GPIO0 |
| GDO0 | GPIO21 |
| SO / MISO | GPIO5 |
| SI / MOSI | GPIO4 |
| SCK | GPIO2 |
| GDO2 | Unconnected |

The latest user-supplied arrangement is CS=0, GDO0=21, MISO=5, MOSI=4, SCK=2; hardware validation of this new mapping is pending. Previously validated mappings were CS=21, GDO0=5, MISO=4, MOSI=3, SCK=1 and CS=34, GDO0=9, MISO=8, MOSI=7, SCK=6. The oldest SPI pins conflict with the LED/button pins. Set the TinyS3 branch in `src/pins.h` to match your actual wiring.

![CC1101 module with annotated header signals, component side](graphics/cc1101-top-pin-labels.png)

See the [TinyS3 pinout](graphics/pins_tinys3.jpg) and [CC1101 underside labels](graphics/cc1101-bottom.png) for the specific hardware used here.

### Heltec WiFi LoRa 32 V2, 433–510 MHz version

No external radio wiring is needed. The Heltec environment selects the built-in SX1278 in **2-FSK mode**, with the same 430.995 MHz center frequency, approximately 39.84 kbit/s rate, `2D D4` sync word, and 11-byte post-sync packet format. Hardware CRC, whitening, and Manchester encoding are disabled; the shared Firefly decoder checks the captured CRC in software. LoRa mode cannot receive these keypad packets. Use the low-band board marked 433–510, rather than the 868/915 MHz version. On 2026-12-14, the user confirmed successful initialization, packet decoding, and OLED display on the Heltec after the PLL-lock startup correction.

The Heltec firmware has no HomeSpan dependency, HomeKit services, pairing, or Wi-Fi startup. RF reception, serial decoding, the OLED, status LED, strip fades, and the GPIO23 switch run locally. Its indicator and strip use Arduino LEDC PWM on separate channels. Existing stored credentials/pairing are not erased by this change.

The [Heltec low-band V2 schematic](https://resource.heltec.cn/download/WiFi_LoRa_32/V2/WiFi_LoRa_32_V2%28433%2C470-510%29.PDF) and the installed Arduino variant establish these connections:

| Function | Heltec GPIO |
| --- | --- |
| Built-in radio CS / reset / DIO0 | 18 / 14 / 26 |
| Built-in radio SCK / MISO / MOSI | 5 / 19 / 27 |
| OLED SDA / SCL / reset | 4 / 15 / 16 |
| Vext power enable, active low | 21 |
| Battery ADC / divider enable, active low | **13 / 21** |
| Single-color onboard LED, active high | 25 |
| External strip MOSFET gate | **22** |
| Active-low external toggle switch | **23**, other terminal to **GND** |

GPIO22 and GPIO23 are free header pins and are not boot-strapping pins. The OLED bus uses explicit GPIO4/15, not the Arduino variant's default I2C pins 21/22. GPIO32/33 are connected to the onboard 32.768 kHz crystal and are left alone; GPIO34/35 are radio DIO pins. No Arduino `LoRa` or Heltec library is needed.

The OLED uses the title `Firefly Decoder` followed by a five-pixel blank spacer, then shows the last received packet. Its valid line includes the packet's RSSI with one decimal, for example `VALID: -82.5dBm`, followed by the transmitter ID, button number(s), and event state. Known panel names from `panel_defs.h` appear in parentheses after the six-digit ID, for example `TX: EAF97F (KITCHEN)` or `TX: EAF958 (SOFA)`; unknown panels show only the ID. Status and other valid message types show their type without inventing a button number. Failed length/CRC checks show `INVALID`, with no trusted transmitter or button. Receiver initialization failures show an offline indication separately. Display updates are coalesced and rate-limited; the serial log retains the full raw packet details.

An upper-right counter shows whole seconds since the last complete packet as `0s`, `1s`, and so on, and stays blank before the first reception. Every complete frame resets it, including repeated, status, and invalid packets. Longer counts use a compact font to keep the header from overlapping. The counter continues while no packets arrive and across receiver retries.

For A5 status packets, the final row shows `Battery: 3.084V` instead of the four raw payload bytes. It uses the same little-endian millivolt interpretation as serial output; this battery interpretation remains provisional. Other unknown message types still show their four payload bytes.

### LILYGO LoRa32 T3 V1.6.1 / V2.1_1.6, 433 MHz SX1278 version

The `lilygo_lora32` environment uses PlatformIO's `ttgo-lora32-v21` board. It has the same standalone features as Heltec: receive-only 430.995 MHz 2-FSK decoding, CRC validation, serial events/counters, OLED packet details/RSSI/age and tentative A5 battery display, status LED, and local RF/wired strip controls with the same fades and off-hold behavior. HomeSpan, HomeKit, and Wi-Fi are disabled. The onboard battery power switch works independently of the firmware. On 2026-12-17, the user confirmed RF reception while operating only on battery power and a working battery-voltage display. The tested firmware revision was not specified. Voltage accuracy, range/runtime, and the strip/switch, status LED, and charging estimate have not been separately validated.

Use the **433 MHz SX1278** model. The [manufacturer schematic](https://github.com/Xinyuan-LilyGO/LilyGo-LoRa-Series/blob/master/schematic/T3_V1.6.1.pdf) and [pin definitions](https://github.com/Xinyuan-LilyGO/LilyGo-LoRa-Series/blob/master/examples/LoRa/Receive_Interrupt/utilities.h) establish the wiring:

| Function | LILYGO GPIO |
| --- | --- |
| Built-in radio CS / reset / DIO0 | 18 / **23** / 26 |
| Built-in radio SCK / MISO / MOSI | 5 / 19 / 27 |
| OLED SDA / SCL | **21 / 22** |
| OLED reset / power enable | None; `oled_reset_pin` and `oled_power_pin` are `-1` |
| Single-color onboard LED, active high | 25 |
| External strip MOSFET gate | **4** |
| Active-low external toggle switch | **13**, other terminal to **GND** |
| Battery ADC | **35** |

**Keep the SD-card slot empty:** GPIO4 and GPIO13 also connect to SD DAT1 and CS. The firmware does not initialize SD. Both pins are on the headers and avoid boot straps. GPIO16/17 are internal flash signals on the ESP32-PICO-D4 revision and are not suitable external connections. Do not copy the Heltec strip/switch wiring: its GPIO22/23 are the LILYGO OLED clock and radio reset. The LILYGO OLED has its own reset circuit and is always powered; the stale Arduino variant definition `OLED_RST=16` is deliberately unused. It receives the same controller-memory clear before display initialization, although firmware cannot hold it in reset during power-up.

### Receiver battery indicator

Heltec V2 and LILYGO show their own battery level as a filled battery icon in the OLED's lower-right corner, beneath the packet text. The icon blinks on/off every 500 ms below 10%. The numeric receiver-voltage footer is disabled by default (`battery_voltage_display_enabled = false` in `src/pins.h`); voltage measurement and the charging bolt remain active. This local reading is separate from the tentative keypad voltage in an A5 packet's `Battery:` text. The serial counter summary still reports receiver battery voltage, estimated percentage, and `charging_estimate` every ten seconds.

To show the optional numeric footer, set `battery_voltage_display_enabled = true`. It displays `3.80v` immediately left of the battery, rounded to two decimal places with a lowercase `v`, and shifts left only while the charging bolt is visible. The voltage stays visible during the low-battery blink. With this option enabled, changes to the displayed voltage refresh the screen even when the icon fill stays the same.

The original **Heltec V2** uses GPIO13 and a 220 kΩ / 100 kΩ divider (voltage multiplier 3.2), enabled by GPIO21 LOW together with the OLED. Heltec V2.1 moved battery sensing to GPIO37; the configured target follows the user's confirmed V2. LILYGO T3 V1.6.1 uses GPIO35 and a 100 kΩ / 100 kΩ divider (multiplier 2). No extra wiring is needed. Each loop takes at most one calibrated ADC sample when its 125 ms interval is due, with an eight-sample moving average. Voltage scaling, calibration, the single-cell Li-ion/LiPo voltage-to-level curve, and icon timing are configurable in `src/pins.h`. The configured level is 0% at or below **3.2 V**, **50% at 3.7 V**, and 100% at or above **4.0 V**, with interpolation through the intermediate points (including 3.6 V = 10%, 3.85 V = 60%, and 3.95 V = 80%). The percentage is an estimate; compare the reported voltage with a meter when calibrating a board.

Neither board connects its charger-status output to the ESP32. At the user's request, a small horizontal lightning bolt beside the icon estimates charging from voltage changes. An averaged-voltage jump of at least **50 mV within two seconds** starts the indication; a drop of at least **50 mV within two seconds** stops it. These thresholds and the short observation window are configurable in `src/pins.h`. Rapid transitions reset the history used for trend detection so old measurements cannot immediately reassert a previous state. The slower fallback still recognizes two consecutive 30-second rises of at least 10 mV, clears on a 20 mV fall in a window, and expires after 120 seconds without a qualifying rise. Voltage changes caused by load changes can still be mistaken for charging or disconnection; the hardware charging LED remains the direct indication. The icon and voltage hide for out-of-range ADC readings, but a plausible voltage on an unloaded charger is not reliable battery-presence detection.

### LED strip and wired toggle button

The board branches in `src/pins.h` select the local wiring:

| Board | Strip PWM | Momentary switch terminals | `toggle_button_gnd_pin` |
| --- | --- | --- | --- |
| TinyS3 | GPIO1 | GPIO35 and GPIO37 | `37`, driven low at startup |
| Heltec V2 | GPIO22 | GPIO23 and GND | `-1`, physical ground |
| LILYGO LoRa32 V2.1_1.6 | GPIO4 | GPIO13 and GND | `-1`, physical ground; SD slot empty |

Firmware enables the switch input's internal pull-up and debounces presses for 20 ms. Holding it produces one toggle, and release rearms it. A button held during initialization must be released before it can toggle.

Configure strip fade timing in `src/pins.h`: `fade_up_ms=500` and `fade_down_ms=2000` are full-scale on/off durations, and `fade_brightness_ms=300` is the duration for HomeKit brightness changes. All values are in milliseconds.

Set `led_drive_pin = -1` to disable the local strip. This omits the Upper Accent HomeKit accessory and skips PWM and wired-button GPIO setup. `toggle_button_pin` and `toggle_button_gnd_pin` are ignored entirely: their GPIOs are neither configured nor read. Local RF mappings are then inactive and do not receive mapped RGB indicator colors; HomeKit button mappings still work. To keep the strip but remove its RF controls, use an empty local mapping as described in section 5.

The strip PWM pin supplies 20 kHz PWM to the gate circuit of a 3.3 V logic-compatible N-channel MOSFET. Use a gate resistor and gate-to-source pull-down, connect source to ground and drain to the strip's negative lead, and connect the strip's positive lead to its 12 V supply. The ESP32 board, MOSFET source, and 12 V supply negative share ground. Power the board through its normal regulated input. The strip output starts off at boot.

The integrated code comes from the Home-LED v0.5 `TINYS3` + `PNGXPRS_UPPER_LED` single-channel LED path. All needed source is in this repository; no other project is needed to build. It retains gamma 2.8, 500 ms full-scale fade up, 2000 ms full-scale fade down, and 300 ms brightness adjustments. Local toggles begin the fade at the next 10 ms update; they do not wait for release, a gesture window, or an Apple Home shortcut. Every panel or wired-button turn-on targets 100% brightness, including after a 50% hold followed by off; it does not restore the previous on level. Apple Home can set a dimmer brightness. Fades run cooperatively on the receiver loop without delays or a second task; synchronous HomeSpan work can still stall that loop.

When the strip is on, pressing kitchen 6, sofa 3, or the wired button starts an off fade. Keep that same button down for **more than 800 ms** to select **50% brightness** instead: the fade continues down to 50% and stops, with HomeKit updated to On/50%. The timer uses locally observed press duration rather than waiting for the keypad's approximately one-second HOLD flag. Releasing sooner completes the off fade. While the decision is pending, the fade cannot fall below 50% (or its starting level if already below 50%); a qualifying hold from below 50% fades up to 50%. Another local press, a HomeKit light command, or a 500 ms RF timeout cancels the pending hold. Turning the strip on does not arm this gesture.

## 3. Build, upload, and discover your panel IDs

Open this folder in VS Code with PlatformIO installed. Keep the pinned platform and library versions in [platformio.ini](platformio.ini) for the initial build. The TinyS3 pre-build script `tools/patch_homespan.py` fixes a HomeSpan 2.1.8 bug that otherwise emits a trailing comma in button permission JSON; keep this script enabled for TinyS3. Heltec and LILYGO do not load HomeSpan or run that patch. Run the equivalent PlatformIO tasks or these commands in a PlatformIO terminal:

```sh
pio run -e um_tinys3
pio run -e um_tinys3 -t upload
pio device monitor -b 115200
```

For the Heltec, select **heltec_wifi_lora_32_V2** in PlatformIO or use:

```sh
pio run -e heltec_wifi_lora_32_V2
pio run -e heltec_wifi_lora_32_V2 -t upload
pio device monitor -e heltec_wifi_lora_32_V2 -b 115200
```

For the LILYGO, select **lilygo_lora32** in PlatformIO or use:

```sh
pio run -e lilygo_lora32
pio run -e lilygo_lora32 -t upload
pio device monitor -e lilygo_lora32 -b 115200
```

`pio run` without `-e` still builds the TinyS3 by default. To check all builds, use `pio run -e um_tinys3 -e heltec_wifi_lora_32_V2 -e lilygo_lora32`. Each TinyS3 keeps its own Wi-Fi credentials and HomeKit pairing in NVS; configure and pair a replacement TinyS3 separately. Heltec and LILYGO require no network configuration.

The firmware flashes the onboard LED ten times (purple on TinyS3), initializes the local controller and radio, then listens. TinyS3 also initializes HomeSpan; Heltec and LILYGO print their local receiver mode and start no network services. The serial monitor should report the selected CC1101 or SX1278 ready at **430.995 MHz**. Press and release one known button on one panel at a time. Unknown panels still produce decoded output, for example:

```text
  UNKNOWN panel=EAF958 button=1 PRESS
  UNKNOWN panel=EAF958 button=1 SHORT_RELEASE
```

Here `EAF958` is the three-byte RF panel ID. This is an example from the sofa panel; use the six hexadecimal digits from your own log. Repeat several times, then test another panel to establish which ID belongs to which location. `UNKNOWN` means the ID has no friendly name in `panel_defs.h`; it does not mean the packet is invalid.

Raw button messages have this observed structure:

```text
0A | EA F9 58 | FA | 01 00 00 00 | 46 EB
     panel ID  type  event masks    CRC
```

The four event bytes represent current press, long hold, short release, and long release masks. For the example mask `01`, a held message has `01 01 00 00`; a short release has `00 00 01 00`; a long release has `00 00 00 01`. CRC bytes change with the message and are checked automatically. The format is inferred from captures and live reception, rather than manufacturer documentation.

## 4. Map the blank positions on your panels

Press each candidate blank independently and copy its panel ID, decoded button number, and raw mask into your worksheet. Repeat with a hold of more than a second and a release. Confirm nearby labeled buttons separately so the physical positions cannot be confused.

The decoder currently assigns these names to the observed masks:

| Decoder button | Mask | Decoder button | Mask |
| --- | --- | --- | --- |
| 1 | `0x01` | 2 | `0x10` |
| 3 | `0x02` | 4 | `0x20` |
| 5 | `0x04` | 6 | `0x40` |
| 7 | `0x08` | 8 | `0x80` |

These numbers do not establish a physical grid order. If your intended blank logs `button=4`, select `button_4_id`, regardless of where that blank sits. Keep the decoder's mask table intact when adapting a compatible panel; customize the selected mappings instead.

## 5. Configure your IDs and HomeKit buttons

All firmware user settings live in two headers: [src/pins.h](src/pins.h) contains hardware and timing settings, and [src/panel_defs.h](src/panel_defs.h) contains panel definitions and HomeKit identity/options. Edit these files, rebuild, and upload after changing the configuration. `led_strip_enabled` and mapping counts are calculated automatically.

### Hardware and behavior: `src/pins.h`

These are the supplied settings; all timing values are in milliseconds unless stated otherwise.

| Settings | Current values | Purpose |
| --- | --- | --- |
| `cc1101_cs_pin`, `cc1101_gdo0_pin`, `cc1101_miso_pin`, `cc1101_mosi_pin`, `cc1101_sck_pin` | `0`, `21`, `5`, `4`, `2` | CC1101 wiring |
| `sx1278_cs_pin`, `sx1278_reset_pin`, `sx1278_dio0_pin`, `sx1278_miso_pin`, `sx1278_mosi_pin`, `sx1278_sck_pin` | Heltec: `18`, `14`, `26`, `19`, `27`, `5`; LILYGO: reset `23`, other pins identical | Built-in radio wiring |
| `FIREFLY_FREQUENCY_HZ` | `430995000UL` | Receiver center frequency in Hz; also supports a `-D` override |
| `led_drive_pin`, `toggle_button_pin`, `toggle_button_gnd_pin` | TinyS3: `1`, `35`, `37`; Heltec: `22`, `23`, `-1`; LILYGO: `4`, `13`, `-1` | Strip PWM, active-low wired button, switch ground; ground `-1` uses physical GND, strip `-1` disables all three |
| `onboard_led_pin`, `indicator_pwm_frequency`, `monochrome_indicator_min` | Heltec/LILYGO: `25`, `5000` Hz, `32` | Single-color indication uses the largest RGB channel with a visible minimum for nonzero values |
| `indicator_pwm_channel`, `indicator_pwm_resolution_bits`, `strip_pwm_channel`, `strip_pwm_resolution_bits` | Heltec/LILYGO: `0`, `8`, `2`, `11` | Independent Arduino LEDC channels/resolutions for the indicator and local strip |
| `oled_sda_pin`, `oled_scl_pin`, `oled_reset_pin`, `oled_power_pin`, `oled_address` | Heltec: `4`, `15`, `16`, `21`, `0x3C`; LILYGO: `21`, `22`, `-1`, `-1`, `0x3C` | OLED wiring; `-1` skips the absent GPIO control |
| `display_update_interval_ms`, `display_i2c_timeout_ms` | Heltec/LILYGO: `100`, `10` | Minimum screen refresh interval and I2C timeout |
| `battery_voltage_display_enabled` | Heltec/LILYGO: `false` | Show the optional numeric receiver-voltage footer |
| `fade_up_ms`, `fade_down_ms`, `fade_brightness_ms` | `500`, `2000`, `300` | Full-scale on/off fades and HomeKit brightness-change duration |
| `strip_pwm_frequency`, `strip_update_interval_ms`, `strip_gamma` | `20000` Hz, `10`, `2.8` | PWM frequency, minimum fade update interval, and output gamma |
| `wired_button_debounce_ms` | `20` | Wired-button press debounce |
| `off_hold_ms`, `off_hold_brightness` | `800`, `50` percent | Hold an off press longer than this threshold to select the dim level |
| `radio_timeout_ms` | `500` | Shared RF continuity timeout for local controls, HomeKit gestures, and button indication |
| `double_press_ms` | `350` | Double-tap window in extended HomeKit mode |
| `wifi_retry_min_seconds`, `wifi_retry_max_seconds`, `wifi_retry_steps` | `20`, `60`, `3` | HomeSpan WiFi retry intervals in seconds and number of increasing steps |
| `wifi_tx_power_quarter_dbm` | `60` (15 dBm) | Maximum WiFi transmit power in quarter-dBm units; 15 dBm restored connection on the user's TinyS3 |
| `led_brightness` | TinyS3: `0x01`; Heltec/LILYGO: `0xFF` | Button/startup level; TinyS3 idle-heartbeat level |
| `indicator_white_max` | TinyS3: `0x80` (128); Heltec/LILYGO: `0xFF` (255) | Maximum strip-indicator level |
| `startup_flash_count`, `startup_flash_ms` | `10`, `100` | Purple startup flash count and duration of each on/off phase |
| `off_flash_period_ms`, `off_flash_duration_ms` | TinyS3: `3000`, `30`; Heltec/LILYGO: `3000`, `0` | Normal idle heartbeat period and on-time; zero disables it |
| `receiver_error_brightness` | TinyS3: `0x08`; Heltec/LILYGO: `0xFF` | Receiver-fault heartbeat level |
| `receiver_error_flash_period_ms`, `receiver_error_flash_duration_ms` | `1000`, `30` | Receiver-fault heartbeat period and on-time |
| `receiver_retry_ms`, `status_interval_ms` | `3000`, `10000` | Radio initialization retry and serial counter intervals |

### Panel definitions and HomeKit identity: `src/panel_defs.h`

Panel IDs, their `panelName()` display strings, both mapping lists, and the following HomeKit settings are defined here:

| Setting | Current value |
| --- | --- |
| `homekit_bridge_name` | `Firefly Bridge` |
| `homekit_bridge_model` | `TinyS3 CC1101 Bridge` |
| `homekit_buttons_name` | `Firefly Buttons` |
| `homekit_buttons_model` | `Firefly RF Buttons` |
| `led_strip_name` | `Upper Accent` |
| `led_strip_model` | `TinyS3 PWM LED Controller` |
| `homekit_manufacturer` | `Ubillos Designs` |
| `FIREFLY_HOMEKIT_EXTENDED_PRESSES` | `0` (single-only); `1` enables double and long presses |

Names and model strings are used when constructing the HomeKit accessories; the strip name also appears in strip serial messages. Wi-Fi credentials and the pairing code are configured through HomeSpan's serial CLI and stored in NVS.

### Map your panels

Edit [src/panel_defs.h](src/panel_defs.h) to replace the example IDs with your discovered IDs. Rename the constants and `panelName()` strings in the same file to match your panel locations if needed. For more panels, add a unique constant and a `panelName()` case for each. Update mapping references when renaming constants.

Configure the two separate arrays in [src/panel_defs.h](src/panel_defs.h). Each entry contains only a panel ID and button mask. Names are generated from `panelName()` and the captured mask-to-button-number table, for example `SOFA Button 5`:

- `local_led_buttons[]` contains immediate local strip controls. These entries never create HomeKit button services. The project uses kitchen 6 and sofa 3.
- `homekit_buttons[]` contains only controls exposed as HomeKit buttons. The project uses sofa 5 for shade up and sofa 6 for shade down.

For example, after replacing the example panel IDs with your discovered IDs:

```cpp
constexpr std::array<PanelButtonMapping, 2> local_led_buttons = {{
    {kitchen_panel_id, button_6_id},
    {sofa_panel_id, button_3_id},
}};

constexpr PanelButtonMapping homekit_buttons[] = {
    {sofa_panel_id, button_5_id},
    {sofa_panel_id, button_6_id},
};
```

Replace these entries with your desired set; do not leave the project's mappings active accidentally. Use one entry per panel/mask pair and update the local `std::array` size to match. Retain at least one entry in the HomeKit array. `local_led_button_count` and `homekit_button_count` follow their respective array sizes. HomeKit mappings always contribute to the mapped RF indicator colors; local mappings contribute only while the strip is enabled.

For a strip controlled only through Apple Home and the wired button, replace the local array with:

```cpp
constexpr std::array<PanelButtonMapping, 0> local_led_buttons = {};
```

This sets `local_led_button_count` to zero without removing the strip accessory, as long as `led_drive_pin` remains enabled.

Only `homekit_buttons[]` order determines HomeKit's persistent `ServiceLabelIndex`, beginning at 1. Finalize this order before pairing and keep it stable afterward. The current shade indices are 1 and 2; earlier firmware advertised them as 3 and 4 alongside two unused local slots. The shade event characteristic IIDs remain 17 and 21; the removed local services are not advertised. After this update, verify both shade actions and the new button labels. If Apple Home retains stale buttons or assignments, remove and re-pair Firefly Bridge. The local LED buttons should not appear as programmable buttons.

Rebuild and upload. Confirm local LED presses produce `Upper Accent` output, and shade presses produce the intended `HomeKit button=1` or `button=2` events.

## 6. Configure Wi-Fi and Apple Home

This section applies only to TinyS3. Heltec and LILYGO create no HomeKit accessories and do not run HomeSpan or Wi-Fi.

In the 115200-baud serial monitor, enter `W` followed by Return and follow HomeSpan's Wi-Fi prompts. Credentials are stored in device NVS, not source files. The initial pairing code is **466-37-726**; HomeSpan's serial command `S <eight digits>` changes it.

Pair **Firefly Bridge** in Apple Home (or the bridge name configured in `panel_defs.h`). With the supplied settings it contains a **Firefly Buttons** accessory with two shade buttons and a separate **Upper Accent** light accessory, which controls the local strip including brightness. The light accessory is omitted when `led_drive_pin == -1`. When upgrading from the earlier standalone accessory, remove it from Apple Home and re-pair with this bridge firmware. Assign sofa button 5 (HomeKit button 1) to shade up and sofa button 6 (HomeKit button 2) to shade down. If upgrading from the four-button bridge layout, verify/reassign these actions and re-pair if Apple Home shows stale entries. Replace scenes or automations targeting the old separate LED module with the new Upper Accent light. Kitchen 6 and sofa 3 need no HomeKit button actions.

By default, `FIREFLY_HOMEKIT_EXTENDED_PRESSES` is `0` in `src/panel_defs.h`. HomeKit is told that only SINGLE is supported. SINGLE fires on the first received press frame, without waiting for release or the 350 ms double-tap window. Repeated press/hold frames and release frames do not produce additional events; two taps produce two SINGLE events. Holding a button produces one SINGLE on press.

Set the define to `1` in that header, or add `-DFIREFLY_HOMEKIT_EXTENDED_PRESSES=1` to PlatformIO `build_flags`, to enable all three gestures. Rebuild and upload after changing it.

| Gesture (extended mode) | HomeKit event |
| --- | --- |
| Tap and release | SINGLE, after the 350 ms double-tap window |
| Tap twice, starting the second press within that window | DOUBLE after the second short release |
| Hold | LONG at the keypad's hold transition, about one second |

In extended mode, a long release does not produce another single press. A tap followed by a hold produces SINGLE then LONG. Repeated RF frames are suppressed as duplicate gestures.

### Toggle a separate HomeKit light with a HomeKit-routed button

The local Upper Accent strip needs no Home shortcut: kitchen 6, sofa 3, and the wired button toggle it directly, with the HomeKit light state updated locally. The following optional method is for a different light and an entry in `homekit_buttons[]`. It adds Home hub processing time:

1. In Apple Home, open **Firefly Buttons**, select the desired button, and choose its **Single Press** action.
2. On the accessory/scene selection screen, scroll down and select **Convert to Shortcut**.
3. Add an **If** action, select the target light's **Power State**, and check whether it is on.
4. In the **If** branch, add a **Control Home** action that turns that light **off**. In **Otherwise**, add a **Control Home** action that turns it **on**. Remove any unused default action.
5. Save, then test a single press with the light initially off and again with it initially on.

Each single press checks the light's current state and reverses it. With extended presses enabled, you can assign the same logic to double or long press instead.

The shortcut runs on the active Apple Home hub, such as a HomePod or Apple TV. The ESP32 sends the button event; the hub checks the light's state and sends the light command. The iPhone is used for setup and does not need to remain present for this button-triggered shortcut. Keep the Home hub powered and connected, with access to both the ESP32 and the light.

Apple documents [converting home automations to shortcuts](https://support.apple.com/guide/shortcuts/apd2a290f633/ios) and [running home automations from the home hub](https://support.apple.com/guide/shortcuts/apddb94c7489/ios).

The proposed panel artwork includes shade and bunk imagery. Shade control remains stateless HomeKit events. It does not provide motor direction, travel limits, or a continuous output while held. Assign actions appropriate to your existing accessory controls.

## 7. Verify operation in your RV

For the supplied mappings, test kitchen 6, sofa 3, and the wired button with Wi-Fi/Home hub unavailable as well as connected: each press should toggle Upper Accent once and repeated/held frames should not toggle again. Check power and brightness control in Apple Home and fading after rapid on/off reversals. With an empty local map, verify that panel presses leave the strip unchanged while Apple Home and the wired button still control it. With `led_drive_pin == -1`, verify that no strip accessory appears and the wired button has no effect. Then test sofa 5/6 against the shade; default single-only mode should fire once on press. If extended presses are enabled, also verify double and long events. Confirm the serial event, the HomeKit button number, and the resulting Home action. Also test every original labeled button to ensure it still performs its original function and does not trigger an unintended HomeKit action. Test at the final receiver location with Wi-Fi connected.

The TinyS3's onboard RGB indications are green for mapped presses (including enabled local LED controls), cyan for mapped holds, and blue for unmapped presses/holds. These colors take priority and use `led_brightness` (`0x01` on TinyS3). When no RF button indication is active, the LED displays the enabled strip's current fading logical brightness in white, scaled to `indicator_white_max` (`0x80`, or 128, on TinyS3). When no button or strip brightness indication is active, it flashes yellow according to `off_flash_duration_ms` and `off_flash_period_ms` (currently 30 ms every three seconds). This heartbeat also runs when the strip is disabled. An RF gap exceeding `radio_timeout_ms` clears the button color. If the CC1101 fails initialization or goes offline after a receiver error, the red fault heartbeat overrides all normal indications: 30 ms on every second at channel brightness `0x08`, dark between flashes. Initialization retries continue every `receiver_retry_ms`; successful initialization restores normal indications. The heartbeat uses nonblocking timing. All these settings live in `pins.h`; `stripIndicatorWhite()` in `led_strip_logic.h` performs the white scaling. Physical colors and the new strip output still need hardware confirmation.

Counters print every ten seconds. Repeated valid frames increase `valid` even when event logs are suppressed. Persistent invalid packets, recoveries, or missing events warrant checking wiring, power, antenna placement, and radio settings. A reception gap over 500 ms can clear gesture state, losing or repeating an event.

On the Heltec and LILYGO, all RGB colors map to the single-color GPIO25 LED. The strip indication follows the logical fade up to full brightness at 100% strip level (`indicator_white_max = 0xFF`, or 255/255 PWM duty). RF button indications and receiver-fault flashes also use full brightness (`led_brightness` and `receiver_error_brightness` are `0xFF`). The normal idle heartbeat is disabled (`off_flash_duration_ms = 0`): with the receiver ready, the indicator stays off when no RF button or strip brightness needs it. Startup flashes, button activity, fading strip brightness, and the receiver-fault heartbeat retain their timing and priorities. The OLED's low-battery blink remains active. Nonzero values have a minimum PWM level of `monochrome_indicator_min` so dim strip levels remain visible. The indicator and strip use independent Arduino LEDC channels; no HomeSpan code is needed. First verify the OLED, LED, external strip/switch wiring (Heltec GPIO22/23; LILYGO GPIO4/13), and CRC-valid RF reception before relying on replacement hardware.

The Heltec's ten startup flashes drive GPIO25 directly at full brightness before PWM attaches. This exercises the LED independently of dimming, using the existing startup timing. Serial `Status LED` lines identify the pin, PWM attachment, and the first nonzero duty/frequency readback. Failed PWM writes fall back to direct on/off GPIO. If only the power LED is visible, watch immediately after reset for these direct startup flashes and capture the `Status LED` log lines; firmware configuration alone cannot confirm that the physical indicator LED is present and working.

On 2026-12-14, the user confirmed the status LED works. It is immediately beside the very bright power LED and can be difficult to distinguish visually.

RF reception and long-hold/release messages have been validated on the project's panels. The integrated HomeKit firmware builds and passes native gesture tests in both configurations, including replay of 917 captured frames. On 2026-12-05, the user confirmed that the uploaded single-only firmware works properly and shortens response delay in Apple Home. No updated latency measurement was supplied; broader range and extended-mode HomeKit gesture validation remain outstanding.

## 8. Make labels for your layout

After confirming the mapping and actions, label your chosen blank positions. The [graphics guide](graphics/README.md) describes the editable SVGs, outlined lettering, PNGs, fonts, and regeneration tools. Download the [white-on-black label set](graphics/keypad-labels.zip) or [black-on-white set](graphics/keypad-labels-black-on-white.zip). Brother label documents are in [labels](labels/).

![White-on-black labels for Upper Accent, Shade Up/Down, and Bunk Up/Down](graphics/labels-preview.png)

Measure your own keypad's available space and print a paper proof before producing labels. Artwork dimensions are design dimensions, not measured physical label sizes. Nunito SemiBold is a visual approximation of the original lettering. Keep your before photo, worksheet, and final layout with your customized project.

## If your panels are not received

First distinguish a radio initialization failure from a listening receiver that sees no valid packets. Initialization failures point to SPI wiring, power, or module compatibility. A listening radio with no packets may indicate a different frequency or protocol.

For the Heltec, an initialization/runtime failure includes a diagnostic line with the stage, register address, expected value, actual value, comparison mask, and chip version. Copy that line along with the following failure message. A failed initialization alone does not establish a hardware fault: SX127x LNA gain reads reflect current AGC gain, and FSK receive-mode bit 0 has a [documented upstream readback workaround](https://github.com/jgromes/RadioLib/issues/276). The driver excludes those unreliable bits, still checks writable settings, and verifies PLL lock for receive startup and ModeReady for standby. It does not require RxReady before a keypad transmission: our AGC triggers on a preamble, while RxReady follows AGC completion. The observed idle IRQ value `0x18` indicates PLL lock and the RSSI threshold flag; it passes startup without requiring `0xC0`. The recognized chip version remains `0x12`; other returned versions are reported for investigation.

The project's **431.06 MHz** capture filenames describe the SDR tuning frequency. They are not a measured modem center. Capture analysis suggested an FSK midpoint near **430.995 MHz**, where the CC1101 subsequently received valid packets. Do not use the older, unverified 315 MHz assumption to choose hardware.

For compatible panels, the CC1101 settings are 2-FSK, 39.871 kbit/s, 57.129 kHz deviation, and 270.833 kHz receive bandwidth. The SX1278 uses 39.841257 kbit/s, 56.518555 kHz deviation, and 125 kHz single-side receive bandwidth (250 kHz total). Both use sync `0x2DD4` and fixed 11-byte post-sync packets. Native radio CRC, whitening, and Manchester encoding are disabled; the captured CRC is checked in software. Set `FIREFLY_FREQUENCY_HZ` in `src/pins.h` to adjust the center frequency, or override it in the existing PlatformIO environment, for example:

```ini
build_flags =
    -D FIREFLY_FREQUENCY_HZ=430995000UL
```

When editing standalone environments' `build_flags`, retain the matching board flag: Heltec uses `-DFIREFLY_BOARD_HELTEC_V2=1`; LILYGO uses `-DFIREFLY_BOARD_LILYGO_LORA32=1`. Set only one. `FIREFLY_STANDALONE_RECEIVER` is derived from them and selects shared standalone features.

Change frequency based on measured reception. If the radio format differs, changing panel IDs will not make the current decoder work. Use an SDR to capture individual taps and holds, keep original recordings, avoid clipped samples, and investigate the actual carrier and modulation first. [tools/analyze_panel_iq.py](tools/analyze_panel_iq.py) is an experimental NumPy-based decoder tuned to this project's 1 Msps CU8 captures. It is not a universal Firefly decoder. An existing capture can be analyzed with a Python interpreter that has NumPy:

```sh
python3 tools/analyze_panel_iq.py captures/panel1-lowgain/button1_431.06M_1000k.cu8 --output /tmp/firefly-analysis.json
```

The [captured button map](captures/panel1-button-map.json) contains messages and evidence. CRC16 uses polynomial `0x8005`, initial value `0xFFFF`, MSB-first processing, no final XOR, and a big-endian checksum over the nine bytes after sync.

`A5` messages are status packets and do not trigger buttons. The serial `battery=…V` interpretation is a hypothesis based on little-endian millivolts; it has not been verified against a measured battery voltage and is not exposed as HomeKit battery telemetry.

## Source map and regression checks

| File | Purpose |
| --- | --- |
| `src/pins.h` | Hardware, RF frequency, strip behavior, gesture timing, and RGB/status settings |
| `src/panel_defs.h` | Panel IDs/names, local and HomeKit mappings, accessory names/models/manufacturer, and gesture mode |
| `src/panel_button_map.h` | Derived mapping counts, generated button names, and mapped masks |
| `src/led_strip_logic.h` | Local RF press routing, PWM fade math, white indicator scale, and wired debounce |
| `src/led_strip.cpp` | Local strip controller, PWM output, wired button, and TinyS3-only HomeKit light |
| `src/firefly_packet.h` | Packet format, CRC, and mask names |
| `src/button_gestures.h` | Gesture recognition and timing |
| `src/homekit_buttons.cpp` | TinyS3-only HomeSpan services and queued notifications |
| `src/radio_receiver.h`, `src/radio_packet.h` | Board-selected receiver and common packet interface |
| `src/cc1101_receiver.cpp` | TinyS3 external CC1101 configuration and reception |
| `src/sx1278_receiver.cpp` | Heltec/LILYGO built-in SX1278 FSK configuration and reception |
| `src/board_ui.cpp`, `src/packet_display.h` | Board indicator, incremental OLED output, and packet text |
| `src/battery_monitor.cpp`, `src/battery_logic.h`, `src/battery_display.h` | Local battery ADC, level/charging estimates, and OLED icon |
| `src/main.cpp` | Serial discovery, LED feedback, and main loop |

`panel_button_map.h` calculates mapping counts, button names, and active mapped masks from the configuration. `firefly_packet.h` contains the captured protocol and has no panel-configuration dependency. The former `panel_ids.h` and `homekit_config.h` files have been removed; their definitions now live in `panel_defs.h`.

The native tests cover the project's original panels, two local LED mappings, and two HomeKit shade mappings. Their fixed panel IDs, expected names, selected buttons, timing expectations, and capture replay expectations must be updated if you customize those values. White-indicator assertions derive their scale from `indicator_white_max`. Native tests do not prove physical RF reception or HomeKit delivery. Build the firmware after configuration changes; use adapted native tests when changing decoding or gesture logic.

Run the native checks below after aligning their expected values with your configuration:

```sh
clang++ -std=c++17 -Wall -Wextra -Werror -Isrc test/check_packet_decoder.cpp -o /tmp/check_firefly_packets
echo 0aeaf958fa0100000046eb | /tmp/check_firefly_packets
clang++ -std=c++17 -Wall -Wextra -Werror -Isrc test/check_homekit_buttons.cpp -o /tmp/check_firefly_homekit
/tmp/check_firefly_homekit </dev/null
clang++ -std=c++17 -Wall -Wextra -Werror -Isrc test/check_led_strip.cpp -o /tmp/check_firefly_led
/tmp/check_firefly_led </dev/null
python3 test/check_optional_led_config.py
clang++ -std=c++17 -Wall -Wextra -Werror -Isrc test/check_packet_display.cpp -o /tmp/check_firefly_display
/tmp/check_firefly_display </dev/null
clang++ -std=c++17 -Wall -Wextra -Werror -DFIREFLY_BOARD_HELTEC_V2=1 -Itest/sx1278_stubs -Isrc src/sx1278_receiver.cpp test/check_sx1278_receiver.cpp -o /tmp/check_sx1278_receiver
/tmp/check_sx1278_receiver
clang++ -std=c++17 -Wall -Wextra -Werror -DFIREFLY_BOARD_HELTEC_V2=1 -Itest/heltec_led_stubs -Isrc src/led_strip.cpp test/check_heltec_led_strip.cpp -o /tmp/check_heltec_led_strip
/tmp/check_heltec_led_strip
clang++ -std=c++17 -Wall -Wextra -Werror -DFIREFLY_BOARD_LILYGO_LORA32=1 -Itest/board_ui_stubs -Isrc src/board_ui.cpp test/check_board_ui.cpp -o /tmp/check_lilygo_board_ui
/tmp/check_lilygo_board_ui
clang++ -std=c++17 -Wall -Wextra -Werror -DFIREFLY_BOARD_HELTEC_V2=1 -Itest/battery_stubs -Isrc src/battery_monitor.cpp test/check_battery_monitor.cpp -o /tmp/check_battery_monitor
/tmp/check_battery_monitor
```

The optional-strip check compiles and runs isolated configurations for an enabled/disabled strip with zero/two local RF inputs, including mapped RGB masks, RF repeat suppression, the wired hold source, and shade events.

The display regression covers nonsequential button masks, all four event fields, simultaneous buttons, status/unknown messages, text bounds, and invalid-packet suppression of untrusted IDs. The SX1278 regression runs the actual driver against a simulated SPI radio: register setup, packet bytes/RSSI, FIFO recovery, failed readbacks, bounded mode/calibration waits, and absence of transmit modes. It cannot establish real RF reception. Define `FIREFLY_BOARD_HELTEC_V2=1` or `FIREFLY_BOARD_LILYGO_LORA32=1` for native gesture/strip checks to exercise the matching standalone configuration; all boards support `FIREFLY_HOMEKIT_EXTENDED_PRESSES=0` and `1`.

The standalone strip regression compiles the actual controller with Arduino GPIO/PWM stubs and no HomeSpan headers. It exercises boot-held switch handling, debounce, RF repeat suppression, fades, off-press holds, and restoration to full brightness. HomeKit gesture tests cover the portable router, which standalone firmware does not call.

Run the standalone driver, strip-controller, board-UI, and battery-monitor commands with either `FIREFLY_BOARD_HELTEC_V2=1` or `FIREFLY_BOARD_LILYGO_LORA32=1`. The board-UI regression checks the actual display/indicator implementation, including absent LILYGO OLED controls, Heltec reset/power sequencing, startup clearing, incremental transfers, I2C/PWM failures, battery fill/blink/bolt pixels, voltage formatting/rounding, text separation, and battery-only changes. Battery-monitor tests exercise the actual ADC driver with stubbed hardware, including board-specific scaling/enables, smoothing, bounded sampling, invalid readings, level interpolation, charging trend/expiry, and millis rollover. Compiling that test without a board flag also checks the TinyS3 no-op.

The integrated regression replays 917 captured frames: six local LED toggles from kitchen button 6, no HomeKit shade events from those recordings, and no extra local toggles from other buttons/status packets. Synthetic scenarios exercise the sofa local control and both shade mappings in single-only and extended modes. The one-frame command above is a decoder smoke check; running the gesture test without stdin exercises its built-in scenarios without replaying capture files.

### PlatformIO toolbar reports `Cannot read properties of undefined (reading 'id')`

This error can come from PlatformIO's VS Code task registry after adding or switching environments, before compilation starts. On this Mac, the extension log identifies `L.runTask`; a fresh Heltec CLI build and IDE metadata generation succeed. The same symptom is [reported upstream](https://community.platformio.org/t/cannot-read-properties-of-undefined-reading-id/38524).

Run **Developer: Reload Window** from the Command Palette (`Cmd+Shift+P` on macOS). Wait for PlatformIO to finish loading its project tasks, then use **PlatformIO → Project Tasks → heltec_wifi_lora_32_V2 → General → Build**. If needed, quit and reopen VS Code. The explicit terminal build bypasses the extension's toolbar task lookup:

```sh
~/.platformio/penv/bin/platformio run -e heltec_wifi_lora_32_V2
```

This symptom does not require changing firmware, platform versions, or pairing data. Recovery of the UI still needs confirmation after reloading.

### Diagnose WiFi connection failures

`wifi:sta is connecting, cannot set config` followed by `ESP_ERR_WIFI_STATE` means a new connection attempt tried to configure WiFi while an earlier attempt was still active. HomeSpan now waits 20–60 seconds between attempts, using its nonblocking retry scheduler, following the [HomeSpan maintainer's workaround](https://github.com/HomeSpan/HomeSpan/discussions/1148). The first attempt still starts immediately. These intervals do not add a connection wait to the receiver loop. This mitigates overlapping retries; successful connection on this hardware remains to be verified.

The firmware logs `WiFi disconnected: reason=... (...)` with the ESP32's numeric reason and description. If connection still fails after uploading, capture the startup log through at least one retry, including these reason lines. Enter `s` for connection status or `Z` to scan available networks. Use `W` to re-enter credentials if needed. The retry changes preserve stored credentials and HomeKit pairing.

The follow-up log reports reason 4 (`ASSOC_EXPIRE`) twice before the first 20-second retry. This can indicate an association-response timeout or an inactivity disconnect reported by the access point; it does not establish a password error. This TinyS3 has never joined this network and is powered by USB. The firmware now limits WiFi TX power to 15 dBm through HomeSpan's `setWifiBegin()` hook after each `WiFi.begin()`. [Unexpected Maker documents full-power/USB stability issues](https://help.unexpectedmaker.com/docs/boards/wifi-stability-issues/) on some ESP32-S3 board revisions and recommends reducing power. On 2026-12-12, the user confirmed connection works after uploading the 15 dBm change. Board revision, network channel, and the exact failure mechanism remain unknown. The disconnect log also includes the driver-reported RSSI, which can be unavailable or stale during a failed connection. Reduced power can reduce range; verify at the final location after connection is restored.

### Diagnose intermittent HomeKit actions

A `HomeKit button=… SINGLE` line means the firmware queued a notification; it does not confirm receipt or action execution by the Home hub. Enter `L 2` and Return in the serial monitor to enable HomeSpan's outgoing event logs, reproduce a failed press, then enter lowercase `s` and Return for Wi-Fi and client status. Capture the RF press, HomeKit line, outgoing `EVENT/1.0` messages, and any connection changes together. Enter `L 0` to restore normal logging. Identify connected client IPs to distinguish the Home hub from a phone.

A user-supplied log exposed malformed `"perms":["pr","ev",]` arrays from the pinned HomeSpan serializer. The build-time fix changes these to valid JSON while preserving stateless event semantics. Its host regression is `python3 test/check_homespan_permissions.py`. The patched firmware builds and passes regression. On 2026-12-05, the user reported that the fix appears to work in initial on-device testing; further reliability testing is ongoing.
