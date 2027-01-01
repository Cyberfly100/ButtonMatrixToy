#pragma once

#include "Rainbow.h"
#include "Ripple.h"

// Plays when the player caught or finished something.
static const uint32_t RAINBOW_RIPPLE_MS = 1000;

// A ring that holds one whole rainbow, `elapsed` milliseconds after it started
// to spread from a Key. Other Keys are left as they are.
inline void drawRainbowRipple(Frame &frame, uint32_t elapsed, uint8_t center) {
  const float width = 2.5f;  // in Keys
  const float progress = static_cast<float>(elapsed) / RAINBOW_RIPPLE_MS;
  drawRing(frame, center, progress, width, [](float behind) {
    return rainbow(static_cast<uint8_t>(behind * 255));
  });
}
