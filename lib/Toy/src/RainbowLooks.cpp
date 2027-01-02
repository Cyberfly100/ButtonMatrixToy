#include "RainbowLooks.h"

RainbowLooks::RainbowLooks() {
  for (uint8_t position = 0; position < RAINBOW_COLORS; position++) {
    looks_[position] = lookOf(rainbow(position));
  }
}

uint8_t RainbowLooks::takeFrom(uint8_t start, float minimumDistance,
                               uint8_t *taken, uint8_t limit) const {
  uint8_t count = 0;
  for (uint8_t steps = 0; steps < RAINBOW_COLORS && count < limit; steps++) {
    const uint8_t position = (start + steps) % RAINBOW_COLORS;
    bool fits = true;
    // The latest first, as it is the most likely to be too close.
    for (uint8_t i = count; i > 0 && fits; i--) {
      fits = distance(taken[i - 1], position) >= minimumDistance;
    }
    if (fits) taken[count++] = position;
  }
  return count;
}

void RainbowLooks::takeFarthestFrom(uint8_t start, uint8_t *taken,
                                    uint8_t count) const {
  // Halves the range that holds the largest distance that works, down to less
  // than 0.1. No two colors are as far apart as its upper end.
  float works = 0;
  float tooFar = 70;
  for (uint8_t i = 0; i < 10; i++) {
    const float middle = (works + tooFar) / 2;
    const bool isEnough = takeFrom(start, middle, taken, count) == count;
    (isEnough ? works : tooFar) = middle;
  }
  takeFrom(start, works, taken, count);
}
