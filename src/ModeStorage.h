#pragma once

#include <stdint.h>

// Keeps the number of the chosen Mode in the microcontroller's flash.

// The saved Mode number, or Toy::NO_MODE if there is none or it is damaged.
uint8_t loadMode();

// Blocks for about 50 ms, at most about 200 ms. If the power is cut meanwhile,
// there is no saved Mode afterwards, but nothing else is affected.
void saveMode(uint8_t number);
