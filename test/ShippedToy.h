// The toy with all its Modes.
#pragma once

#include <ModeList.h>

#include "HandheldToy.h"

// Powered on at the given time, with the saved Mode of this number.
struct ShippedToy : HandheldToy {
  ModeList modeList;

  ShippedToy(uint8_t savedMode, uint32_t seed, uint32_t startTime)
      : HandheldToy(ModeList::COUNT, seed, startTime) {
    for (uint8_t i = 0; i < ModeList::COUNT; i++) {
      modes[i] = modeList.modes()[i];
    }
    toy.start(now, {savedMode, Toy::NO_BRIGHTNESS});
  }
};
