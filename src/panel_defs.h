#pragma once

#include <stdint.h>
#include <array>
#include "firefly_packet.h"

// Set to 1 (or override with -D) to enable double and long HomeKit presses.
// Single-only mode emits one SINGLE on press, without waiting for release.
#ifndef FIREFLY_HOMEKIT_EXTENDED_PRESSES
#define FIREFLY_HOMEKIT_EXTENDED_PRESSES 0
#endif
static_assert(FIREFLY_HOMEKIT_EXTENDED_PRESSES == 0 ||
              FIREFLY_HOMEKIT_EXTENDED_PRESSES == 1,
              "FIREFLY_HOMEKIT_EXTENDED_PRESSES must be 0 or 1");

namespace firefly {

constexpr bool homekit_extended_presses = FIREFLY_HOMEKIT_EXTENDED_PRESSES != 0;
constexpr char homekit_bridge_name[] = "Firefly Bridge";
constexpr char homekit_bridge_model[] = "TinyS3 CC1101 Bridge";
constexpr char homekit_buttons_name[] = "Firefly Buttons";
constexpr char homekit_buttons_model[] = "Firefly RF Buttons";
constexpr char led_strip_name[] = "Upper Accent";
constexpr char led_strip_model[] = "TinyS3 PWM LED Controller";
constexpr char homekit_manufacturer[] = "Ubillos Designs";

struct PanelButtonMapping {
    uint32_t panel_id;
    uint8_t mask;
};

constexpr uint32_t kitchen_panel_id = 0xEAF97F;
constexpr uint32_t sofa_panel_id = 0xEAF958;

inline const char *panelName(uint32_t panel_id) {
    switch (panel_id) {
        case kitchen_panel_id: return "KITCHEN";
        case sofa_panel_id: return "SOFA";
        default: return "UNKNOWN";
    }
}

// Local RF controls never create HomeKit programmable-button services.
// Use std::array<PanelButtonMapping, 0> local_led_buttons = {} for no RF controls.
constexpr std::array<PanelButtonMapping, 2> local_led_buttons = {{
    {kitchen_panel_id, button_6_id},
    {sofa_panel_id, button_3_id},
}};

// Only this list is advertised as HomeKit buttons. Its order is the persistent
// HomeKit ServiceLabelIndex, starting at 1.
constexpr PanelButtonMapping homekit_buttons[] = {
    {sofa_panel_id, button_5_id},
    {sofa_panel_id, button_6_id},
};

}  // namespace firefly
