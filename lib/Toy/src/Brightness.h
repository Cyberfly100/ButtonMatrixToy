#pragma once

#include <math.h>

#include "Frame.h"

// In radians. The sine rises from 0 to 1 and falls back over a half turn.
static const float HALF_TURN = 3.14159265f;

// A color at a brightness from 0, which is off, to 1, which is unchanged.
inline Color scaled(const Color &color, float level) {
  return {static_cast<uint8_t>(lroundf(color.r * level)),
          static_cast<uint8_t>(lroundf(color.g * level)),
          static_cast<uint8_t>(lroundf(color.b * level))};
}

// How sharply a fade-out drops at first; higher is sharper.
static const float FADE_OUT_STEEPNESS = 4.0f;

// Brightness from 1 to 0 while a fade-out progresses from 0 to 1. The
// exponential curve is shifted down slightly so that it actually reaches 0
// instead of cutting off.
inline float fadeOutLevel(float progress) {
  const float end = expf(-FADE_OUT_STEEPNESS);
  return (expf(-FADE_OUT_STEEPNESS * progress) - end) / (1.0f - end);
}
