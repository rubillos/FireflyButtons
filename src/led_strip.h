#pragma once

#include "firefly_packet.h"

void initializeLedStripPins();
void beginLedStrip();
void handleLedStripPacket(const firefly::Packet &packet);
void pollLedStrip();
uint8_t ledStripIndicatorWhite();
