#pragma once

#include <Toy.h>

// Keeps the Settings in the microcontroller's flash.

// The saved Settings, or Toy::NO_MODE and Toy::NO_BRIGHTNESS if there are none
// or they are damaged.
Settings loadSettings();

// Blocks for about 50 ms, at most about 200 ms. If the power is cut meanwhile,
// there are no saved Settings afterwards, but nothing else is affected.
void saveSettings(const Settings &settings);
