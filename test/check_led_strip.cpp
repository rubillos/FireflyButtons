// Native local LED regression. Optional stdin: recording_index timestamp_ms packet_hex.
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>
#include "led_strip_logic.h"

void near(float actual, float expected) {
    if (std::fabs(actual - expected) >= 0.001f) {
        std::cerr << "Expected " << expected << ", got " << actual << '\n';
    }
    assert(std::fabs(actual - expected) < 0.001f);
}

void checkFades() {
    firefly::LedStripFade fade;
    near(fade.duty(), 0);
    fade.set(true, 100, false, 100);
    fade.tick(110);
    near(fade.level(), 2);  // Starts at the first 10 ms tick, no Home hub wait.
    fade.tick(350);
    near(fade.level(), 50);
    near(fade.duty(), std::pow(0.5f, 2.8f) * 100);
    fade.tick(600);
    near(fade.duty(), 100);
    fade.set(false, 100, false, 600);
    fade.tick(1600);
    near(fade.level(), 50);
    fade.set(true, 100, false, 1600);  // Reverse midway through fading off.
    fade.tick(1850);
    near(fade.level(), 100);
    fade.set(true, 40, true, 1850);
    fade.tick(2000);
    near(fade.level(), 70);
    fade.tick(2150);
    near(fade.level(), 40);
    fade.set(false, 40, false, 2150);
    fade.tick(4000);
    near(fade.duty(), 0);
    // Cancelling a fade at its starting level must also cancel its old target.
    fade.set(true, 100, false, 4000);
    fade.set(false, 100, false, 4000);
    fade.tick(4500);
    near(fade.duty(), 0);
    firefly::LedStripFade rollover;
    rollover.set(true, 100, false, UINT32_MAX - 249);
    rollover.tick(250);
    near(rollover.level(), 100);
    assert(firefly::stripIndicatorWhite(0) == 0);
    assert(firefly::stripIndicatorWhite(0.1f) == 1);
    assert(firefly::stripIndicatorWhite(50) == (indicator_white_max + 1) / 2);
    assert(firefly::stripIndicatorWhite(100) == indicator_white_max);
}

void checkWiredButton() {
    firefly::LedStripWiredButton button;
    button.begin(false, 0);
    assert(!button.isDown());
    assert(!button.update(true, 100));
    assert(!button.update(false, 105));
    assert(!button.update(true, 110));
    assert(!button.update(true, 129));
    assert(button.update(true, 130));
    assert(button.isDown());
    assert(!button.update(true, 1000));
    assert(!button.update(false, 1010));
    assert(!button.isDown());  // Release observation cancels hold before debounce.
    assert(!button.update(false, 1030));
    assert(!button.update(true, 1100));
    assert(button.update(true, 1120));
    button.begin(true, UINT32_MAX - 100);  // Held during boot: wait for release.
    assert(!button.update(true, UINT32_MAX - 50));
    assert(!button.update(false, UINT32_MAX - 30));
    assert(!button.update(false, UINT32_MAX - 10));
    assert(!button.update(true, UINT32_MAX - 5));
    assert(button.update(true, 15));
}

void checkRfButtons() {
    static_assert(firefly::local_led_button_count == 2);
    static_assert(firefly::mappedButtonMask(firefly::kitchen_panel_id) == 0x40);
    static_assert(firefly::mappedButtonMask(firefly::sofa_panel_id) == 0x46);
    static_assert(firefly::mappedButtonMask(0x123456) == 0);
    firefly::LedStripButtonRouter router;
    std::vector<size_t> toggles;
    auto packet = [&](uint32_t panel, uint8_t pressed, uint8_t held,
                      uint8_t released, uint32_t timestamp, uint8_t type = 0xFA) {
        router.onPacket({panel, type, {pressed, held, released, 0}}, timestamp,
                        [&](size_t index) { toggles.push_back(index); });
    };
    packet(firefly::kitchen_panel_id, 0x40, 0, 0, 100);
    assert(router.isDown(0, 100));
    assert(router.isDown(0, 600));
    assert(!router.isDown(0, 601));
    assert(!router.isDown(firefly::local_led_button_count, 100));
    assert((toggles == std::vector<size_t>{0}));
    packet(firefly::sofa_panel_id, 0x02, 0, 0, 110);
    for (uint32_t timestamp = 150; timestamp < 1500; timestamp += 50) {
        packet(firefly::kitchen_panel_id, 0x40, 0x40, 0, timestamp);
        packet(firefly::sofa_panel_id, 0x02, 0x02, 0, timestamp);
    }
    assert((toggles == std::vector<size_t>{0, 1}));
    packet(firefly::kitchen_panel_id, 0, 0, 0x40, 1500);
    assert(!router.isDown(0, 1500));
    packet(firefly::kitchen_panel_id, 0, 0, 0x40, 1550);
    packet(firefly::kitchen_panel_id, 0x40, 0, 0, 1600);
    assert((toggles == std::vector<size_t>{0, 1, 0}));
    packet(firefly::sofa_panel_id, 0x44, 0, 0, 1650);  // Shade controls only.
    packet(firefly::kitchen_panel_id, 0x40, 0x40, 0, 1700, 0xA5);
    packet(0x123456, 0x40, 0, 0, 1750);
    assert(toggles.size() == 3);
    packet(firefly::kitchen_panel_id, 0x40, 0, 0, 2200);  // Lost release timeout.
    assert(toggles.size() == 4);
    firefly::LedStripButtonRouter rollover;
    size_t count = 0;
    const firefly::Packet pressed{firefly::sofa_panel_id, 0xFA, {2, 0, 0, 0}};
    rollover.onPacket(pressed, UINT32_MAX - 100, [&](size_t) { ++count; });
    rollover.onPacket(pressed, 100, [&](size_t) { ++count; });
    assert(count == 1);
    assert(rollover.isDown(1, 100));
}

void checkOffHold() {
    firefly::LedStripOffHold hold;
    assert(!hold.update(true, 1000));
    hold.begin(true, 0, 100);
    assert(hold.source() == 0);
    assert(hold.isPending());
    assert(!hold.update(true, 899));
    assert(!hold.update(true, 900));  // Requires more than 0.8 seconds.
    assert(hold.update(true, 901));
    assert(!hold.update(true, 2000));  // One transition for the whole hold.
    assert(!hold.isPending());

    // Full-brightness off fade continues smoothly down to 50%, rather than
    // stopping immediately at ~60% or jumping straight to 50% at the threshold.
    firefly::LedStripFade fade;
    fade.set(true, 100, false, 0);
    fade.tick(500);
    hold.begin(true, 0, 500);
    fade.set(true, hold.pendingTarget(fade.level()), false, 500);
    fade.tick(1300);
    near(fade.level(), 60);
    assert(hold.update(true, 1301));
    fade.set(true, hold.hold_brightness, false, 1301);
    fade.tick(1901);
    near(fade.level(), 50);
    fade.tick(5000);
    near(fade.level(), 50);

    // A quick release continues to 0; a dim start is protected at its floor
    // while deciding, without brightening in response to a short press.
    hold.begin(true, hold.wired_source, 5000);
    assert(hold.source() == hold.wired_source);
    near(hold.pendingTarget(100), 50);
    near(hold.pendingTarget(20), 20);
    fade.set(true, hold.pendingTarget(fade.level()), false, 5000);
    fade.tick(5200);
    near(fade.level(), 50);
    assert(!hold.update(false, 5200));
    assert(!hold.update(true, 5900));  // Release permanently cancelled eligibility.
    fade.set(false, 50, false, 5200);
    fade.tick(6200);
    near(fade.level(), 0);

    hold.begin(false, 1, 6000);  // Turning on must never arm hold-to-dim.
    assert(!hold.update(true, 7000));
    hold.begin(true, 0, 8000);
    hold.cancel();  // An Apple Home write supersedes the off press.
    assert(!hold.update(true, 8900));
    hold.begin(true, 0, 9000);
    hold.begin(true, 1, 9400);  // A later off press owns the new decision.
    assert(hold.source() == 1);
    assert(!hold.update(true, 9801));
    assert(hold.update(true, 10201));
    hold.begin(true, 0, 11000);
    assert(!hold.update(false, 11501));  // RF timeout cancels an active press.
    assert(!hold.update(true, 11900));
    hold.begin(true, 0, UINT32_MAX - 400);
    assert(!hold.update(true, 399));
    assert(hold.update(true, 400));
}

void replayCaptures() {
    firefly::LedStripButtonRouter router;
    int recording = 0;
    int previous_recording = 0;
    uint32_t timestamp = 0;
    std::string encoded;
    size_t packet_count = 0;
    size_t total_toggles = 0;
    size_t recording_toggles = 0;
    auto finish = [&]() {
        assert(recording_toggles == (previous_recording == 6 ? 6u : 0u));
    };
    while (std::cin >> recording >> timestamp >> encoded) {
        if (recording != previous_recording) {
            finish();
            router = {};
            recording_toggles = 0;
            previous_recording = recording;
        }
        assert(encoded.size() == firefly::packet_length * 2);
        uint8_t bytes[firefly::packet_length];
        for (size_t index = 0; index < sizeof(bytes); ++index) {
            bytes[index] = std::stoul(encoded.substr(index * 2, 2), nullptr, 16);
        }
        firefly::Packet packet;
        assert(firefly::decodePacket(bytes, sizeof(bytes), packet));
        router.onPacket(packet, timestamp, [&](size_t index) {
            assert(index == 0);
            ++recording_toggles;
            ++total_toggles;
        });
        ++packet_count;
    }
    finish();
    std::cout << "Capture replay: " << packet_count << " packets -> "
              << total_toggles << " local LED toggles.\n";
}

int main() {
    checkFades();
    checkWiredButton();
    checkRfButtons();
    checkOffHold();
    replayCaptures();
    std::cout << "Local LED fades, 50% off holds, PWM gamma, RF routing, debounce, and rollover passed.\n";
}
