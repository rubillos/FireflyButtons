#pragma once

#include <stddef.h>
#include <stdint.h>
#include "firefly_packet.h"
#include "panel_ids.h"

namespace firefly {

// User-provided keypad button numbers, using the captured RF mask order.
constexpr uint8_t button_1_mask = button_masks[0];
constexpr uint8_t button_2_mask = button_masks[1];
constexpr uint8_t button_3_mask = button_masks[2];
constexpr uint8_t button_4_mask = button_masks[3];
constexpr uint8_t button_5_mask = button_masks[4];
constexpr uint8_t button_6_mask = button_masks[5];
constexpr uint8_t button_7_mask = button_masks[6];
constexpr uint8_t button_8_mask = button_masks[7];

struct HomeKitButtonMapping {
    uint32_t panel_id;
    uint8_t mask;
    const char *name;
};

// Order is the persistent HomeKit ServiceLabelIndex, starting at 1.
constexpr HomeKitButtonMapping homekit_buttons[] = {
    {kitchen_panel_id, button_6_mask, "Kitchen Button 6"},
    {sofa_panel_id, button_3_mask, "Sofa Button 3"},
    {sofa_panel_id, button_5_mask, "Sofa Button 5"},
    {sofa_panel_id, button_6_mask, "Sofa Button 6"},
};
constexpr size_t homekit_button_count = sizeof(homekit_buttons) / sizeof(homekit_buttons[0]);

}  // namespace firefly
