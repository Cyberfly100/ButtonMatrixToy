// The toy with all its Modes, in the order of src/main.cpp.
#pragma once

#include <Fade.h>
#include <Memory.h>
#include <Pairs.h>
#include <Simon.h>
#include <Snake.h>
#include <Spot.h>

#include "HandheldToy.h"

// Powered on at the given time, with the saved Mode of this number.
struct ShippedToy : HandheldToy {
  Fade fade;
  Snake snake;
  Simon simon;
  Spot spot;
  Pairs pairs;
  Memory memory;

  ShippedToy(uint8_t savedMode, uint32_t seed, uint32_t startTime)
      : HandheldToy(6, seed, startTime) {
    modes[0] = &fade;
    modes[1] = &snake;
    modes[2] = &simon;
    modes[3] = &spot;
    modes[4] = &pairs;
    modes[5] = &memory;
    toy.start(now, {savedMode, Toy::NO_BRIGHTNESS});
  }
};
