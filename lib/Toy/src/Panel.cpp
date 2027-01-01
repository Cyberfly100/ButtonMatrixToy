#include "Panel.h"

#include "Rainbow.h"
#include "RainbowLooks.h"
#include "Shuffle.h"

// Tries every color as the first one at most once, beginning at a random one.
// At a distance of 20, a third of them work, and at most 31 in a row do not, so
// this takes a few milliseconds on the board. From 16 down all of them work.
static void chooseColors(float minimumDistance, RandomSource &random,
                         uint8_t (&chosen)[Panel::COLORS]) {
  const RainbowLooks looks;
  const uint8_t first = random.below(RAINBOW_COLORS);
  for (uint8_t i = 0; i < RAINBOW_COLORS; i++) {
    const uint8_t start = (first + i) % RAINBOW_COLORS;
    const uint8_t count =
        looks.takeFrom(start, minimumDistance, chosen, Panel::COLORS);
    if (count == Panel::COLORS) return;
  }
}

void Panel::fill(float minimumDistance, RandomSource &random) {
  uint8_t chosen[COLORS] = {};
  chooseColors(minimumDistance, random, chosen);

  for (uint8_t i = 0; i < KEY_COUNT; i++) positions_[i] = chosen[i / 2];
  shuffle(positions_, KEY_COUNT, random);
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
