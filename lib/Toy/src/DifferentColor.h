#pragma once

#include "ColorDistance.h"
#include "Rainbow.h"
#include "RandomSource.h"

// A random position on the rainbow that is clearly different from another. For
// any color, that is true of at least 4 in 9 others.
inline uint8_t drawDifferentColor(uint8_t previous, RandomSource &random) {
  const ColorLook previousLook = lookOf(rainbow(previous));
  while (true) {
    const uint8_t color = random.below(RAINBOW_COLORS);
    const ColorLook look = lookOf(rainbow(color));
    if (colorDistance(previousLook, look) >= MINIMUM_CLEAR_CHANGE) return color;
  }
}
