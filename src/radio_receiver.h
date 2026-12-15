#pragma once

#include "pins.h"

#if FIREFLY_STANDALONE_RECEIVER
#include "sx1278_receiver.h"
using RadioReceiver = Sx1278Receiver;
#else
#include "cc1101_receiver.h"
using RadioReceiver = Cc1101Receiver;
#endif
