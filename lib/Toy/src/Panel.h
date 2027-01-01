#pragma once

#include "Frame.h"
#include "RandomSource.h"

// A Panel: which color is on which Key, and which Keys are still in play. What
// the player gets to see of it is up to the Mode.
class Panel {
 public:
  static const uint8_t COLORS = KEY_COUNT / 2;

  // Brings all Keys into play with new colors, every two of which are at least
  // this far apart, as in ColorDistance.h. Neighbors on the rainbow are hardly
  // farther apart than needed, so the closer the colors, the less of it they
  // cover. There is no such choice for every distance above 17, so check before
  // using one.
  void fill(float minimumDistance, RandomSource &random);

  Color colorOf(uint8_t key) const;  // also of a Key out of play
  bool arePartners(uint8_t a, uint8_t b) const;

  bool isInPlay(uint8_t key) const { return inPlay_[key]; }
  void takeOut(uint8_t key) { inPlay_[key] = false; }
  bool isEmpty() const;

 private:
  uint8_t positions_[KEY_COUNT] = {};  // of the colors on the rainbow
  bool inPlay_[KEY_COUNT] = {};
};
