#pragma once

#include <math.h>

#include "Frame.h"

// The straight-line distance between two Keys.
inline float distance(uint8_t a, uint8_t b) {
  const int rows = a / KEYS_PER_SIDE - b / KEYS_PER_SIDE;
  const int columns = a % KEYS_PER_SIDE - b % KEYS_PER_SIDE;
  return sqrtf(rows * rows + columns * columns);
}

// How far the Key is that lies farthest from this one.
inline float farthestDistance(uint8_t from) {
  float farthest = 0;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    farthest = fmaxf(farthest, distance(from, key));
  }
  return farthest;
}

// Draws a ring that grows from a Key until it has left the whole grid, while
// `progress` goes from 0 to 1. The ring is `width` Keys wide. `colorAt` gives
// its color from 0 at its front to 1 at its back. Other Keys are left as is.
inline void drawRing(Frame &frame, uint8_t center, float progress, float width,
                     Color (*colorAt)(float behind)) {
  const float front = progress * (farthestDistance(center) + width);

  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const float behind = (front - distance(center, key)) / width;
    if (behind < 0 || behind >= 1) continue;
    frame.keys[key] = colorAt(behind);
  }
}
