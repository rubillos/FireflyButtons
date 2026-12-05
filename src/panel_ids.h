#pragma once

#include <stdint.h>

namespace firefly {

constexpr uint32_t kitchen_panel_id = 0xEAF97F;
constexpr uint32_t sofa_panel_id = 0xEAF958;

inline const char *panelName(uint32_t panel_id) {
    switch (panel_id) {
        case kitchen_panel_id: return "KITCHEN";
        case sofa_panel_id: return "SOFA";
        default: return "UNKNOWN";
    }
}

}  // namespace firefly
