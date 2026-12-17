#pragma once

#include <stdint.h>

namespace firefly {

struct BatteryStatus {
    bool valid = false;
    uint16_t millivolts = 0;
    uint8_t percent = 0;
    // An estimate from sustained voltage rise, not a charger-status input.
    bool charging = false;
};

}  // namespace firefly

void beginBatteryMonitor();
void pollBatteryMonitor();
const firefly::BatteryStatus &boardBatteryStatus();
