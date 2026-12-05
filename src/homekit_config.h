#pragma once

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
}
