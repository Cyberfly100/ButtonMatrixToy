#pragma once

#include <math.h>

#include "Frame.h"

// A color in the OKLab color space, where equal distances look about equally
// different. See https://bottosson.github.io/posts/oklab/.
struct Oklab {
  float lightness;
  float a;  // from green to red
  float b;  // from blue to yellow
};

// A color and how it looks.
struct ColorLook {
  Oklab oklab;
  float blue;  // the blue channel, from 0 to 1
};

// The lights are linear, so the channels are taken as they are, without gamma
// decoding. This takes three cube roots, so convert each color only once when
// comparing many, and not on every update.
inline Oklab oklab(const Color &color) {
  const float r = color.r / 255.0f;
  const float g = color.g / 255.0f;
  const float b = color.b / 255.0f;
  const float l =
      cbrtf(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
  const float m =
      cbrtf(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
  const float s =
      cbrtf(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
  return {0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,
          1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,
          0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s};
}

inline ColorLook lookOf(const Color &color) {
  return {oklab(color), color.b / 255.0f};
}

// How much less different two colors look if both are fully blue. On the lights,
// blues look far more alike than OKLab says, while it is right about the other
// colors. Found by trying it on the board.
static const float SHARED_BLUE_DISCOUNT = 0.5f;

// How different two colors look. Neighbors on the rainbow are 0.4 to 1.0 apart,
// and its most different colors 67.
inline float colorDistance(const ColorLook &first, const ColorLook &second) {
  const Oklab &x = first.oklab;
  const Oklab &y = second.oklab;
  const float lightness = x.lightness - y.lightness;
  const float a = x.a - y.a;
  const float b = x.b - y.b;
  const float sharedBlue = fminf(first.blue, second.blue);
  return 100 * sqrtf(lightness * lightness + a * a + b * b) *
         (1 - SHARED_BLUE_DISCOUNT * sharedBlue);
}

// Between two colors that follow each other, so that the player notices the
// change at once.
static const float MINIMUM_CLEAR_CHANGE = 25;
