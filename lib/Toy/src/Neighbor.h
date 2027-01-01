#pragma once

#include "Frame.h"

// Directions are numbered clockwise: up, right, down, left.
static const uint8_t DIRECTIONS = 4;
static const uint8_t BACK = 2;  // added to one, gives its opposite

static const uint8_t OUTSIDE = KEY_COUNT;  // stands for beyond the edges

// The next Key in a direction, or OUTSIDE.
inline uint8_t neighbor(uint8_t key, uint8_t direction) {
  const uint8_t row = key / KEYS_PER_SIDE;
  const uint8_t column = key % KEYS_PER_SIDE;
  switch (direction) {
    case 0:
      return row > 0 ? key - KEYS_PER_SIDE : OUTSIDE;
    case 1:
      return column < KEYS_PER_SIDE - 1 ? key + 1 : OUTSIDE;
    case 2:
      return row < KEYS_PER_SIDE - 1 ? key + KEYS_PER_SIDE : OUTSIDE;
    default:
      return column > 0 ? key - 1 : OUTSIDE;
  }
}
