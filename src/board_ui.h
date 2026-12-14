#pragma once

#include <stdint.h>

#include "firefly_packet.h"

void beginBoardUi();
// Enable dimming after the startup flashes have exercised the LED directly.
void enableBoardIndicatorPwm();
void writeBoardIndicator(uint8_t red, uint8_t green, uint8_t blue);
// A null packet means CRC/length invalid; do not display its untrusted fields.
void showPacketOnDisplay(const firefly::Packet *packet, float rssi_dbm);
void showReceiverOnDisplay(bool ready);
void pollBoardDisplay();
