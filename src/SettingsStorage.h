#pragma once

#include <Toy.h>

// Keeps the Settings in the microcontroller's flash.

// The latest Settings that were saved completely, or Toy::NO_MODE,
// Toy::NO_BRIGHTNESS, no Best Scores and an empty Picture if there are none.
Settings loadSettings();

// Blocks for about 50 ms, at most about 200 ms. If the power is cut meanwhile,
// the Settings saved before are still there.
void saveSettings(const Settings &settings);
