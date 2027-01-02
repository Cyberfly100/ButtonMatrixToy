#pragma once

#include <stdint.h>

// Saves power on the battery: stops the processor until a Key event, unless a
// computer is connected. Stopping it also takes the toy off USB.

// To be called once, after the pin of the button board's interrupt line has
// been set up. The line is low while Key events are waiting.
void prepareStandby(uint8_t interruptPin);

// To be called again and again while the Toy is not asleep. Brings the toy back
// to USB after standby, as if it had just been plugged in.
void keepUsbOn();

// Returns after the next Key event, be it a press or a release. Returns at once
// if one is waiting, if a computer is connected and awake, or for no reason, so
// it has to be called again and again. millis() stands still meanwhile.
void standByUnlessComputerIsAwake();
