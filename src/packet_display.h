#pragma once

#include <stdio.h>
#include <string.h>

#include "firefly_packet.h"
#include "panel_defs.h"

namespace firefly {

class PacketReceptionAge {
public:
    void onPacket(uint32_t now_ms) {
        seen_packet = true;
        last_update_ms = now_ms;
        elapsed_ms = 0;
    }

    void update(uint32_t now_ms) {
        if (!seen_packet) return;
        // Poll regularly so unsigned deltas preserve time across millis wrap.
        elapsed_ms += static_cast<uint32_t>(now_ms - last_update_ms);
        last_update_ms = now_ms;
    }

    void format(char *buffer, size_t capacity) const {
        if (!seen_packet) {
            if (capacity > 0) buffer[0] = '\0';
        } else {
            snprintf(buffer, capacity, "%llus", static_cast<unsigned long long>(elapsed_ms / 1000));
        }
    }

private:
    bool seen_packet = false;
    uint32_t last_update_ms = 0;
    uint64_t elapsed_ms = 0;
};

// The built-in 6-pixel font fits 21 characters across the 128-pixel OLED.
struct PacketDisplayText {
    // Title, reserved blank spacer, then four rows of packet/receiver details.
    char lines[6][22] = {};
    char packet_age[24] = {};
};

inline PacketDisplayText packetDisplayText(const Packet *packet, float rssi_dbm) {
    PacketDisplayText text;
    snprintf(text.lines[0], sizeof(text.lines[0]), "Firefly Decoder");
    if (!packet) {
        snprintf(text.lines[2], sizeof(text.lines[2]), "INVALID");
        return text;
    }
    snprintf(text.lines[2], sizeof(text.lines[2]), "VALID: %.1fdBm", rssi_dbm);
    const char *panel_name = panelName(packet->panel_id);
    if (strcmp(panel_name, "UNKNOWN") != 0) {
        snprintf(text.lines[3], sizeof(text.lines[3]), "TX: %06lX (%s)",
                 static_cast<unsigned long>(packet->panel_id), panel_name);
    } else {
        snprintf(text.lines[3], sizeof(text.lines[3]), "TX: %06lX",
                 static_cast<unsigned long>(packet->panel_id));
    }
    if (packet->message_type == status_message_type) {
        snprintf(text.lines[4], sizeof(text.lines[4]), "STATUS (%02X)", packet->message_type);
        snprintf(text.lines[5], sizeof(text.lines[5]), "Battery: %.3fV",
                 candidateBatteryMillivolts(*packet) / 1000.0);
        return text;
    }
    if (packet->message_type != button_message_type) {
        snprintf(text.lines[4], sizeof(text.lines[4]), "TYPE: %02X", packet->message_type);
        snprintf(text.lines[5], sizeof(text.lines[5]), "%02X %02X %02X %02X",
                 packet->data[0], packet->data[1], packet->data[2], packet->data[3]);
        return text;
    }
    const uint8_t button_mask = packet->data[0] | packet->data[1] |
                                packet->data[2] | packet->data[3];
    size_t written = static_cast<size_t>(snprintf(text.lines[4], sizeof(text.lines[4]), "Button: "));
    bool first_button = true;
    if (button_mask == 0xFF) {
        // Eight comma-separated numbers would exceed the 21-character row.
        snprintf(text.lines[4], sizeof(text.lines[4]), "Button: 1-8");
        first_button = false;
    } else {
        for (size_t button_index = 0; button_index < sizeof(button_masks); ++button_index) {
            if (!(button_mask & button_masks[button_index])) continue;
            written += static_cast<size_t>(snprintf(text.lines[4] + written,
                                                   sizeof(text.lines[4]) - written,
                                                   "%s%u", first_button ? "" : ",",
                                                   static_cast<unsigned>(button_index + 1)));
            first_button = false;
        }
    }
    if (first_button) {
        snprintf(text.lines[4], sizeof(text.lines[4]), "Button: none");
        snprintf(text.lines[5], sizeof(text.lines[5]), "NO BUTTON EVENT");
        return text;
    }
    // Held packets also retain the current-press bit. Show HOLD for that bit,
    // while retaining PRESS if a different button is pressed simultaneously.
    const bool events[] = {
        (packet->data[0] & static_cast<uint8_t>(~packet->data[1])) != 0,
        packet->data[1] != 0, packet->data[2] != 0, packet->data[3] != 0,
    };
    unsigned event_count = 0;
    size_t single_event = 0;
    for (size_t event_index = 0; event_index < 4; ++event_index) {
        if (events[event_index]) {
            ++event_count;
            single_event = event_index;
        }
    }
    constexpr const char *full_names[] = {"PRESS", "HOLD", "SHORT RELEASE", "LONG RELEASE"};
    constexpr const char *short_names[] = {"PRESS", "HOLD", "SREL", "LREL"};
    if (event_count == 1) {
        snprintf(text.lines[5], sizeof(text.lines[5]), "%s", full_names[single_event]);
    } else {
        written = 0;
        for (size_t event_index = 0; event_index < 4; ++event_index) {
            if (!events[event_index]) continue;
            written += static_cast<size_t>(snprintf(text.lines[5] + written,
                                                   sizeof(text.lines[5]) - written,
                                                   "%s%s", written == 0 ? "" : " ",
                                                   short_names[event_index]));
        }
    }
    return text;
}

inline PacketDisplayText receiverDisplayText(bool ready) {
    PacketDisplayText text;
    snprintf(text.lines[0], sizeof(text.lines[0]), "Firefly Decoder");
    snprintf(text.lines[2], sizeof(text.lines[2]), "%s", ready ? "Listening..." : "Receiver offline");
    if (!ready) snprintf(text.lines[3], sizeof(text.lines[3]), "Retrying radio...");
    return text;
}

}  // namespace firefly
