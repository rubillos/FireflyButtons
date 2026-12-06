#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "firefly_packet.h"
#include "panel_ids.h"

namespace firefly {

struct PanelButtonMapping {
    uint32_t panel_id;
    uint8_t mask;
};

// Local RF controls never create HomeKit programmable-button services.
constexpr PanelButtonMapping local_led_buttons[] = {
    {kitchen_panel_id, button_6_id},
    {sofa_panel_id, button_3_id},
};
constexpr size_t local_led_button_count = sizeof(local_led_buttons) / sizeof(local_led_buttons[0]);

// Only this list is advertised as HomeKit buttons. Its order is the persistent
// HomeKit ServiceLabelIndex, starting at 1.
constexpr PanelButtonMapping homekit_buttons[] = {
    {sofa_panel_id, button_5_id},
    {sofa_panel_id, button_6_id},
};
constexpr size_t homekit_button_count = sizeof(homekit_buttons) / sizeof(homekit_buttons[0]);

inline void formatPanelButtonName(const PanelButtonMapping &mapping, char *buffer, size_t capacity) {
    for (size_t index = 0; index < sizeof(button_masks) / sizeof(button_masks[0]); ++index) {
        if (mapping.mask == button_masks[index]) {
            snprintf(buffer, capacity, "%s Button %u", panelName(mapping.panel_id),
                     static_cast<unsigned>(index + 1));
            return;
        }
    }
    snprintf(buffer, capacity, "%s Mask %02X", panelName(mapping.panel_id),
             static_cast<unsigned>(mapping.mask));
}

constexpr uint8_t mappedButtonMask(uint32_t panel_id) {
    uint8_t mask = 0;
    for (const auto &mapping : local_led_buttons) {
        if (mapping.panel_id == panel_id) mask |= mapping.mask;
    }
    for (const auto &mapping : homekit_buttons) {
        if (mapping.panel_id == panel_id) mask |= mapping.mask;
    }
    return mask;
}

}  // namespace firefly
