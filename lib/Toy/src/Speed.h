#pragma once

#include <stdint.h>

// The duration of a step after it got a percentage shorter, rounded to the
// nearest millisecond, but never below the minimum.
inline uint32_t shortenedStep(uint32_t stepMs, uint32_t percent,
                              uint32_t minimumMs) {
  const uint32_t shortened = (stepMs * (100 - percent) + 50) / 100;
  return shortened < minimumMs ? minimumMs : shortened;
}
