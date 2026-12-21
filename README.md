# Firefly Buttons

The blank spaces on some Firefly RV keypads hide working switches. Press one and the keypad sends a radio message, just as it does for a labeled button. **Firefly Buttons** lets an ESP32 use that message to dim an LED strip or trigger an action in Apple Home.

This project started in a **2020 Thor Miramar 32.2** with a Firefly Gas Multiplex System V6 and Spyder SSP-17 RF keypads (model `BSSPZZFP4`). The receiver listens without transmitting Firefly commands or changing the factory controller. Check each blank for an existing function before assigning it a new one.

[Setup guide](GUIDE.md) · [Panel mappings](src/panel_defs.h) · [Wiring and timing](src/pins.h) · [Label artwork](graphics/README.md) · [Captured packets](captures/panel1-button-map.json)

## What the blank buttons do

| Original keypad | Proposed label mockup |
| :---: | :---: |
| ![Kitchen keypad with a blank on the right of the third row](graphics/kitchen-keypad-original.png) | ![Kitchen design mockup with Upper Accent in the blank position](graphics/kitchen-keypad-latest-mockup.png) |
| ![Sofa keypad with three blank positions](graphics/sofa-keypad-original.png) | ![Sofa design mockup with Upper Accent, Shade Up and Shade Down](graphics/sofa-keypad-latest-mockup.png) |

The left column shows the original kitchen and sofa keypads. The right column shows design mockups. The updated bunk icons identify the existing cab bunk controls, which keep their factory functions.

| Panel | Decoded button | Mask | Action with the supplied configuration |
| --- | --- | --- | --- |
| Kitchen `EAF97F` | 6 | `0x40` | Toggle Upper Accent locally |
| Sofa `EAF958` | 3 | `0x02` | Toggle the same strip locally |
| Sofa `EAF958` | 5 | `0x04` | HomeKit button 1, assigned to Shade Up in Apple Home |
| Sofa `EAF958` | 6 | `0x40` | HomeKit button 2, assigned to Shade Down in Apple Home |

A tap turns the strip on at full brightness or fades it off. With the strip on, hold the button for more than **800 ms** to select **50%** brightness. The local buttons and optional wired switch work without Wi-Fi. Shade actions require the TinyS3 and an existing shade accessory in Apple Home.

## Choose a receiver

| Board | Radio | PlatformIO environment | Features |
| --- | --- | --- | --- |
| Unexpected Maker TinyS3 | External 433 MHz CC1101, 26 MHz crystal | `um_tinys3` (default) | HomeKit bridge, RGB indicator, local strip |
| Heltec WiFi LoRa 32 V2, 433–510 MHz | Built-in SX1278 | `heltec_wifi_lora_32_V2` | Standalone OLED decoder, battery indicator, local strip |
| LILYGO LoRa32 T3 V1.6.1 / V2.1_1.6, 433 MHz | Built-in SX1278 | `lilygo_lora32` | Standalone OLED decoder, battery indicator, local strip |

All three listen at **430.995 MHz** using **2-FSK**. The LoRa boards run their radios in FSK mode and need no network or pairing. The `431.06M` in the [recording filenames](captures/panel1-lowgain/) is the SDR tuning frequency. Similar-looking keypads may use a different protocol.

## Try it in your RV

1. **Connect the radio.** On TinyS3 use 3.3 V and GND, with CS, GDO0, MISO, MOSI and SCK on GPIOs **0, 21, 5, 4 and 2** respectively. These are the current defaults. Earlier wiring was tested on hardware, and this layout still needs verification. The standalone boards need no external radio wiring. Check the [wiring tables](GUIDE.md#2-assemble-the-receiver) before adding the strip or switch. Keep the LILYGO SD slot empty.
2. **Build and upload.** Open the project in PlatformIO and run the commands below from its terminal. Change the first line for your board. To use the receiver without a strip, first set `led_drive_pin = -1` in the correct board section of [pins.h](src/pins.h).

   ```sh
   board=um_tinys3
   pio run -e "$board"
   pio run -e "$board" -t upload
   pio device monitor -e "$board" -b 115200
   ```

3. **Identify each blank.** Tap one position at a time, then hold and release it. Record the six-digit panel ID, button number and press mask from the serial log. An unfamiliar panel appears as `UNKNOWN`. Button numbers come from the [observed masks](GUIDE.md#4-map-the-blank-positions-on-your-panels), so check the physical layout on your own panel.

   ```text
   SOFA panel=EAF958 button=3 PRESS
   SOFA panel=EAF958 button=3 SHORT_RELEASE
   ```

4. **Assign actions.** Replace the example IDs in [panel_defs.h](src/panel_defs.h). For the example above, `{sofa_panel_id, button_3_id}` in `local_led_buttons` selects the local strip. Put programmable Apple Home buttons in `homekit_buttons`. Their order determines their HomeKit button numbers. [Review the mapping examples](GUIDE.md#map-your-panels), then rebuild and upload.
5. **Verify each action.** A single press should produce one action even though the keypad repeats its packets. Check that the original controls still work, then test reception at the final mounting location. If the receiver starts but no valid messages appear, see [radio troubleshooting](GUIDE.md#if-your-panels-are-not-received).

## Apple Home on TinyS3

In the serial monitor, enter `S <eight digits>` using your own eight-digit pairing code. Enter `W` and follow the Wi-Fi prompts. Pair **Firefly Bridge** in Apple Home and assign actions to **Firefly Buttons**. The optional **Upper Accent** light also exposes power and brightness. The default sends a single event immediately on press. See the [HomeKit guide](GUIDE.md#6-configure-wi-fi-and-apple-home) to enable double and long presses.

To toggle a separate light, open the button’s **Single Press** action and choose **Convert to Shortcut**. Add an **If** that checks the light’s **Power State**. Turn the light off if it is on, and turn it on under **Otherwise**. The active Apple Home hub runs the shortcut. The local strip needs no shortcut.

## Try the decoder without hardware

This example feeds a captured sofa button 1 press to the C++17 decoder. Run it from the repository root with Clang installed.

```sh
clang++ -std=c++17 -Wall -Wextra -Werror -Isrc test/check_packet_decoder.cpp -o /tmp/check_firefly_packets
echo 0aeaf958fa0100000046eb | /tmp/check_firefly_packets
```

The test checks the packet length, CRC, single-bit error rejection and hold fields. The [test guide](GUIDE.md#source-map-and-regression-checks) shows how to replay all 917 valid captured packets and run the other native checks. The [capture analyzer](tools/analyze_panel_iq.py) and [button map](captures/panel1-button-map.json) document how the format was inferred from the recordings.

## Make labels

Measure your keypad and print a paper proof first. The [artwork guide](graphics/README.md) covers the SVGs, fonts and generation tools. Download the [white-on-black labels](graphics/keypad-labels.zip) or [black-on-white labels](graphics/keypad-labels-black-on-white.zip), or open the [Brother label files](labels/).
