#pragma once

#include "Frame.h"

// How many different colors the rainbow has. Positions from here on repeat it.
static const uint8_t RAINBOW_COLORS = 255;

// A color on the rainbow: position 0 is green, then red, blue and back to
// green at 255.
inline Color rainbow(uint8_t position) {
  const uint8_t part = position % 85;
  const uint8_t rising = part * 3;
  const uint8_t falling = 255 - rising;
  switch (position / 85) {
    case 0:
      return {rising, falling, 0};
    case 1:
      return {falling, 0, rising};
    case 2:
      return {0, rising, falling};
    default:
      return {0, 255, 0};
  }
}

// The fixed color of a Key in the gradient across the whole grid.
inline Color keyColor(uint8_t key) { return rainbow(key * 255 / KEY_COUNT); }
