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

// A color on the way from one to another, which it reaches at a share of 1.
inline Color mixed(const Color &from, const Color &to, float share) {
  return {static_cast<uint8_t>(lroundf(from.r + (to.r - from.r) * share)),
          static_cast<uint8_t>(lroundf(from.g + (to.g - from.g) * share)),
          static_cast<uint8_t>(lroundf(from.b + (to.b - from.b) * share))};
}

// Breathes from 1 down to the minimum and back once per period.
inline float breath(uint32_t elapsed, uint32_t periodMs, float minimum) {
  const float progress = static_cast<float>(elapsed % periodMs) / periodMs;
  const float swell = (1 + cosf(progress * 2 * HALF_TURN)) / 2;
  return minimum + swell * (1 - minimum);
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
