#pragma once

#include <Settings.h>

// Keeps the Settings in the microcontroller's flash.

// The latest Settings that were saved completely, or NOTHING_SAVED if there are
// none.
Settings loadSettings();

// Blocks for about 50 ms, at most about 200 ms. If the power is cut meanwhile,
// the Settings saved before are still there.
void saveSettings(const Settings &settings);
