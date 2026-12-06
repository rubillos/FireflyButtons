#pragma once

#include "firefly_packet.h"

void initializeLedStripPins();
void createLedStripService();
void handleLedStripPacket(const firefly::Packet &packet);
void pollLedStrip();
uint8_t ledStripIndicatorWhite();
