#pragma once

#include "firefly_packet.h"

void beginHomeKit();
void handleHomeKitPacket(const firefly::Packet &packet);
void pollHomeKit();
