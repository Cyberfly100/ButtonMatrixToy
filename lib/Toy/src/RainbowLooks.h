#pragma once

#include "ColorDistance.h"
#include "Rainbow.h"

// How all colors of the rainbow look, to choose some that are far enough apart.
// Making one takes three cube roots per color, and it fills 4 KB, so make it
// once per choice and do not keep it.
class RainbowLooks {
 public:
  RainbowLooks();

  // Between two positions on the rainbow, as in ColorDistance.h.
  float distance(uint8_t a, uint8_t b) const {
    return colorDistance(looks_[a], looks_[b]);
  }

  // Goes along the rainbow once and takes each color that is far enough from
  // all those taken before, until there are `limit` of them. Returns how many
  // it took. Neighbors are hardly farther apart than needed.
  uint8_t takeFrom(uint8_t start, float minimumDistance, uint8_t *taken,
                   uint8_t limit) const;

  // Takes this many colors in the same way, and as far apart as that allows.
  void takeFarthestFrom(uint8_t start, uint8_t *taken, uint8_t count) const;

 private:
  ColorLook looks_[RAINBOW_COLORS];
};
