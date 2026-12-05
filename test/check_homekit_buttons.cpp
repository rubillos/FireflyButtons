// Native routing/gesture regression. Optional stdin: recording_index timestamp_ms packet_hex.
#include <assert.h>
#include <iostream>
#include <string>
#include <utility>
#include <vector>
#include "button_gestures.h"

using Event = std::pair<size_t, firefly::SwitchEvent>;
using Events = std::vector<Event>;
constexpr uint8_t kitchen_mask = firefly::homekit_buttons[0].mask;

struct Fixture {
    firefly::HomeKitButtonRouter router;
    Events events;

    void packet(uint32_t panel, uint8_t pressed, uint8_t held, uint8_t short_release,
                uint8_t long_release, uint32_t now_ms, uint8_t type = 0xFA) {
        firefly::Packet packet{panel, type, {pressed, held, short_release, long_release}};
        router.onPacket(packet, now_ms, [this](size_t index, firefly::SwitchEvent event) {
            events.emplace_back(index, event);
        });
    }

    void tick(uint32_t now_ms) {
        router.tick(now_ms, [this](size_t index, firefly::SwitchEvent event) {
            events.emplace_back(index, event);
        });
    }
};

void checkImmediatePress() {
    Fixture fixture;
    fixture.packet(0xEAF958, 2, 0, 0, 0, 100);
    if constexpr (firefly::homekit_extended_presses) {
        assert(fixture.events.empty());
        fixture.packet(0xEAF958, 0, 0, 2, 0, 200);
        fixture.tick(549);
        assert(fixture.events.empty());
        fixture.tick(550);
    } else {
        assert((fixture.events == Events{{1, firefly::SwitchEvent::single_press}}));
        for (uint32_t timestamp = 150; timestamp < 1500; timestamp += 50) {
            fixture.packet(0xEAF958, 2, 2, 0, 0, timestamp);
        }
        fixture.packet(0xEAF958, 0, 0, 0, 2, 1500);
        fixture.packet(0xEAF958, 0, 0, 0, 2, 1550);
        fixture.tick(2000);
    }
    assert((fixture.events == Events{{1, firefly::SwitchEvent::single_press}}));
}

void checkMappingAndRepeats() {
    for (size_t index = 0; index < firefly::homekit_button_count; ++index) {
        Fixture fixture;
        const auto &mapping = firefly::homekit_buttons[index];
        for (uint32_t timestamp = 100; timestamp < 300; timestamp += 50) {
            fixture.packet(mapping.panel_id, mapping.mask, 0, 0, 0, timestamp);
        }
        for (uint32_t timestamp = 300; timestamp < 800; timestamp += 50) {
            fixture.packet(mapping.panel_id, 0, 0, mapping.mask, 0, timestamp);
        }
        fixture.tick(1500);
        assert((fixture.events == Events{{index, firefly::SwitchEvent::single_press}}));
    }
    Fixture ignored;
    // Kitchen button 3, sofa button 4, an unknown panel, and A5 telemetry are unmapped.
    for (const auto &packet : {firefly::Packet{0xEAF97F, 0xFA, {2, 0, 0, 0}},
                               firefly::Packet{0xEAF958, 0xFA, {0x20, 0, 0, 0}},
                               firefly::Packet{0x123456, 0xFA, {4, 0, 0, 0}},
                               firefly::Packet{0xEAF97F, 0xA5, {4, 4, 4, 4}}}) {
        ignored.router.onPacket(packet, 100, [&](size_t index, firefly::SwitchEvent event) {
            ignored.events.emplace_back(index, event);
        });
    }
    ignored.packet(0xEAF97F, 4, 0, 0, 0, 300);  // former kitchen button 5 mapping
    ignored.packet(0xEAF97F, 0, 0, 4, 0, 400);
    ignored.tick(2000);
    assert(ignored.events.empty());
}

void checkDoubleAndSeparateTaps() {
    Fixture double_tap;
    double_tap.packet(0xEAF958, 2, 0, 0, 0, 100);
    double_tap.packet(0xEAF958, 0, 0, 2, 0, 200);
    double_tap.packet(0xEAF958, 2, 0, 0, 0, 400);
    double_tap.tick(600);  // first single is suspended while the second press is down
    double_tap.packet(0xEAF958, 0, 0, 2, 0, 650);
    double_tap.packet(0xEAF958, 0, 0, 2, 0, 700);
    double_tap.tick(2000);
    if constexpr (firefly::homekit_extended_presses) {
        assert((double_tap.events == Events{{1, firefly::SwitchEvent::double_press}}));
    } else {
        assert((double_tap.events == Events{{1, firefly::SwitchEvent::single_press},
                                           {1, firefly::SwitchEvent::single_press}}));
    }

    Fixture separate;
    separate.packet(0xEAF958, 4, 0, 0, 0, 100);
    separate.packet(0xEAF958, 0, 0, 4, 0, 200);
    separate.tick(550);
    separate.packet(0xEAF958, 4, 0, 0, 0, 800);
    separate.packet(0xEAF958, 0, 0, 4, 0, 900);
    separate.tick(1250);
    assert((separate.events == Events{{2, firefly::SwitchEvent::single_press},
                                      {2, firefly::SwitchEvent::single_press}}));
}

void checkHoldAndRelease() {
    Fixture fixture;
    for (uint32_t timestamp = 100; timestamp < 1100; timestamp += 50) {
        fixture.packet(0xEAF958, 0x40, 0, 0, 0, timestamp);
    }
    for (uint32_t timestamp = 1100; timestamp < 2100; timestamp += 50) {
        fixture.packet(0xEAF958, 0x40, 0x40, 0, 0, timestamp);
    }
    for (uint32_t timestamp = 2100; timestamp < 2600; timestamp += 50) {
        fixture.packet(0xEAF958, 0, 0, 0, 0x40, timestamp);
    }
    fixture.tick(4000);
    assert((fixture.events == Events{{3, (firefly::homekit_extended_presses ? firefly::SwitchEvent::long_press :
                                           firefly::SwitchEvent::single_press)}}));

    Fixture missed_hold;
    missed_hold.packet(0xEAF958, 2, 0, 0, 0, 100);
    missed_hold.packet(0xEAF958, 0, 0, 0, 2, 200);
    missed_hold.tick(2000);
    assert((missed_hold.events == Events{{1, (firefly::homekit_extended_presses ? firefly::SwitchEvent::long_press :
                                           firefly::SwitchEvent::single_press)}}));

    Fixture tap_then_hold;
    tap_then_hold.packet(0xEAF97F, kitchen_mask, 0, 0, 0, 100);
    tap_then_hold.packet(0xEAF97F, 0, 0, kitchen_mask, 0, 200);
    for (uint32_t timestamp = 300; timestamp < 1300; timestamp += 50) {
        tap_then_hold.packet(0xEAF97F, kitchen_mask, 0, 0, 0, timestamp);
    }
    tap_then_hold.packet(0xEAF97F, kitchen_mask, kitchen_mask, 0, 0, 1300);
    tap_then_hold.packet(0xEAF97F, 0, 0, 0, kitchen_mask, 1400);
    tap_then_hold.tick(2500);
    assert((tap_then_hold.events == Events{{0, firefly::SwitchEvent::single_press},
                                          {0, (firefly::homekit_extended_presses ? firefly::SwitchEvent::long_press :
                                           firefly::SwitchEvent::single_press)}}));
}

void checkIndependentButtonsAndTimeouts() {
    Fixture simultaneous;
    simultaneous.packet(0xEAF958, 6, 0, 0, 0, 100);
    simultaneous.packet(0xEAF97F, kitchen_mask, 0, 0, 0, 120);
    simultaneous.packet(0xEAF958, 0, 0, 6, 0, 200);
    simultaneous.packet(0xEAF97F, 0, 0, kitchen_mask, 0, 220);
    simultaneous.tick(600);
    if constexpr (firefly::homekit_extended_presses) {
        assert((simultaneous.events == Events{{0, firefly::SwitchEvent::single_press},
                                              {1, firefly::SwitchEvent::single_press},
                                              {2, firefly::SwitchEvent::single_press}}));
    } else {
        assert((simultaneous.events == Events{{1, firefly::SwitchEvent::single_press},
                                              {2, firefly::SwitchEvent::single_press},
                                              {0, firefly::SwitchEvent::single_press}}));
    }
    Fixture lost_release;
    lost_release.packet(0xEAF958, 2, 0, 0, 0, 100);
    lost_release.tick(1000);
    lost_release.packet(0xEAF958, 0, 0, 2, 0, 1100);
    lost_release.tick(2000);
    assert(lost_release.events.size() == (firefly::homekit_extended_presses ? 0 : 1));

    Fixture rollover;
    rollover.packet(0xEAF97F, kitchen_mask, 0, 0, 0, UINT32_MAX - 200);
    rollover.packet(0xEAF97F, 0, 0, kitchen_mask, 0, UINT32_MAX - 100);
    rollover.tick(249);
    assert((rollover.events == Events{{0, firefly::SwitchEvent::single_press}}));
}

void replayCapturedPackets() {
    Fixture fixture;
    int recording = 0;
    int current_recording = 0;
    uint32_t timestamp = 0;
    uint32_t last_timestamp = 0;
    size_t packet_count = 0;
    size_t event_count = 0;
    std::string encoded;
    auto finish_recording = [&]() {
        if (!current_recording) return;
        fixture.tick(last_timestamp + 1000);
        if (current_recording == 6) {
            assert(fixture.events.size() == 6);
            for (const auto &event : fixture.events) {
                assert((event == Event{0, firefly::SwitchEvent::single_press}));
            }
        } else {
            assert(fixture.events.empty());
        }
        event_count += fixture.events.size();
    };
    while (std::cin >> recording >> timestamp >> encoded) {
        if (recording != current_recording) {
            finish_recording();
            fixture = Fixture{};
            current_recording = recording;
        }
        assert(encoded.size() == firefly::packet_length * 2);
        uint8_t bytes[firefly::packet_length];
        for (size_t index = 0; index < sizeof(bytes); ++index) {
            bytes[index] = std::stoul(encoded.substr(index * 2, 2), nullptr, 16);
        }
        firefly::Packet packet;
        assert(firefly::decodePacket(bytes, sizeof(bytes), packet));
        fixture.router.onPacket(packet, timestamp, [&](size_t index, firefly::SwitchEvent event) {
            fixture.events.emplace_back(index, event);
        });
        last_timestamp = timestamp;
        ++packet_count;
    }
    finish_recording();
    std::cout << "Capture replay: " << packet_count << " packets -> " << event_count << " mapped events.\n";
}

int main() {
    checkImmediatePress();
    checkMappingAndRepeats();
    checkDoubleAndSeparateTaps();
    checkHoldAndRelease();
    checkIndependentButtonsAndTimeouts();
    replayCapturedPackets();
    std::cout << "HomeKit mappings, gestures, repeats, missing releases, and timer rollover passed.\n";
}
