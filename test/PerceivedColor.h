// The tests' own idea of how different colors look and where they lie on the
// rainbow, worked out only from the colors shown.
#pragma once

#include <math.h>
#include <unity.h>

#include "HandheldToy.h"

// The straight-line distance in OKLab times 100, with the channels taken as
// linear light. See https://bottosson.github.io/posts/oklab/.
inline double perceivedDistance(const Color &a, const Color &b) {
  static const double TO_LMS[3][3] = {
      {0.4122214708, 0.5363325363, 0.0514459929},
      {0.2119034982, 0.6806995451, 0.1073969566},
      {0.0883024619, 0.2817188376, 0.6299787005}};
  static const double TO_LAB[3][3] = {
      {0.2104542553, 0.7936177850, -0.0040720468},
      {1.9779984951, -2.4285922050, 0.4505937099},
      {0.0259040371, 0.7827717662, -0.8086757660}};
  const double rgb[2][3] = {{a.r / 255.0, a.g / 255.0, a.b / 255.0},
                            {b.r / 255.0, b.g / 255.0, b.b / 255.0}};
  double difference[3] = {};  // of the cube roots
  for (int i = 0; i < 3; i++) {
    double lms[2] = {};
    for (int j = 0; j < 3; j++) {
      lms[0] += TO_LMS[i][j] * rgb[0][j];
      lms[1] += TO_LMS[i][j] * rgb[1][j];
    }
    difference[i] = cbrt(lms[0]) - cbrt(lms[1]);
  }
  double sum = 0;
  for (const double(&row)[3] : TO_LAB) {
    double value = 0;
    for (int j = 0; j < 3; j++) value += row[j] * difference[j];
    sum += value * value;
  }
  return 100 * sqrt(sum);
}

// How many different colors the rainbow has.
static const int RAINBOW_LENGTH = 255;

// The place of a color on the rainbow, from 0 (green) over 85 (red) and 170
// (blue) up to 254. Checks that the color is on it, at full strength.
inline int rainbowPosition(const Color &color) {
  TEST_ASSERT_EQUAL_MESSAGE(255, color.r + color.g + color.b, "strength");
  TEST_ASSERT_EQUAL_MESSAGE(0, color.r % 3 + color.g % 3 + color.b % 3,
                            "not on the rainbow");
  if (color.b == 0) return color.r / 3;
  if (color.g == 0) return 85 + color.b / 3;
  TEST_ASSERT_EQUAL_MESSAGE(0, color.r, "three channels");
  return (170 + color.g / 3) % RAINBOW_LENGTH;
}

// How many steps along the rainbow lead from one color to another, the short
// way around: from -127 to 127, where the sign tells the side. As the number of
// colors is odd, no color is equally far both ways.
inline int stepsAlongRainbow(const Color &from, const Color &to) {
  const int steps = rainbowPosition(to) - rainbowPosition(from);
  if (steps > RAINBOW_LENGTH / 2) return steps - RAINBOW_LENGTH;
  if (steps < -(RAINBOW_LENGTH / 2)) return steps + RAINBOW_LENGTH;
  return steps;
}
