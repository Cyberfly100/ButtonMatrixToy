#include "Panel.h"

#include "ColorDistance.h"
#include "Rainbow.h"

// Goes along the rainbow once and takes each color that is far enough from all
// those taken before. Returns whether that gives enough colors.
static bool takeColorsFrom(uint8_t start, float minimumDistance,
                           const Oklab (&looks)[RAINBOW_COLORS],
                           uint8_t (&taken)[Panel::COLORS]) {
  uint8_t count = 0;
  for (uint8_t steps = 0; steps < RAINBOW_COLORS; steps++) {
    const uint8_t position = (start + steps) % RAINBOW_COLORS;
    bool fits = true;
    // The latest first, as it is the most likely to be too close.
    for (uint8_t i = count; i > 0 && fits; i--) {
      fits = colorDistance(looks[taken[i - 1]], looks[position]) >=
             minimumDistance;
    }
    if (!fits) continue;
    taken[count++] = position;
    if (count == Panel::COLORS) return true;
  }
  return false;
}

// Tries every color as the first one at most once, beginning at a random one.
// At a distance of 20, a third of them work, and at most 31 in a row do not, so
// this takes a few milliseconds on the board. From 16 down all of them work.
static void chooseColors(float minimumDistance, RandomSource &random,
                         uint8_t (&chosen)[Panel::COLORS]) {
  Oklab looks[RAINBOW_COLORS];
  for (uint8_t position = 0; position < RAINBOW_COLORS; position++) {
    looks[position] = oklab(rainbow(position));
  }
  const uint8_t first = random.below(RAINBOW_COLORS);
  for (uint8_t i = 0; i < RAINBOW_COLORS; i++) {
    const uint8_t start = (first + i) % RAINBOW_COLORS;
    if (takeColorsFrom(start, minimumDistance, looks, chosen)) return;
  }
}

void Panel::fill(float minimumDistance, RandomSource &random) {
  uint8_t chosen[COLORS] = {};
  chooseColors(minimumDistance, random, chosen);

  uint8_t keys[KEY_COUNT];
  for (uint8_t i = 0; i < KEY_COUNT; i++) keys[i] = i;
  for (uint8_t left = KEY_COUNT; left > 0; left--) {
    const uint8_t drawn = random.below(left);
    positions_[keys[drawn]] = chosen[(left - 1) / 2];
    keys[drawn] = keys[left - 1];
  }
  for (bool &inPlay : inPlay_) inPlay = true;
}

Color Panel::colorOf(uint8_t key) const { return rainbow(positions_[key]); }

bool Panel::arePartners(uint8_t a, uint8_t b) const {
  return a != b && positions_[a] == positions_[b];
}

bool Panel::isEmpty() const {
  for (bool inPlay : inPlay_) {
    if (inPlay) return false;
  }
  return true;
}
