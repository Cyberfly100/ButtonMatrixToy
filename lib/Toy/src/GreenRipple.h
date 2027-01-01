#pragma once

#include <math.h>

#include "Brightness.h"
#include "Ripple.h"

// Plays when the player got something right and the Run goes on.
static const uint32_t GREEN_RIPPLE_MS = 500;

// A ring that is brightest in its middle, `elapsed` milliseconds after it
// started to spread from a Key. Other Keys are left as they are.
inline void drawGreenRipple(Frame &frame, uint32_t elapsed, uint8_t center) {
  const float width = 2.5f;  // in Keys
  const float progress = static_cast<float>(elapsed) / GREEN_RIPPLE_MS;
  drawRing(frame, center, progress, width, [](float behind) {
    return scaled({0, 255, 0}, sinf(behind * HALF_TURN));
  });
}
