#pragma once

#include "Frame.h"
#include "KeySet.h"
#include "RandomSource.h"

// All 16 Keys.
static const KeySet WHOLE_GRID = 0xFFFF;

// The grid of a Puzzle in Flood: which of a few colors is on which Key. What
// these look like is up to the Mode. They are numbered from 0.
//
// Only the Area ever changes its color, so the grid stays as it was first, and
// the Area alone tells how far the player is.
class FloodPuzzle {
 public:
  static const uint8_t MAXIMUM_COLORS = 6;

  // Gives each Key one of so many colors at random, so some may be missing.
  void fill(uint8_t colors, RandomSource &random);

  uint8_t colors() const { return colors_; }
  bool hasEveryColor() const;
  // As first shown.
  uint8_t colorOf(uint8_t key) const;

  // The Area at first, from the corner that belongs to the player.
  KeySet startingArea(uint8_t corner) const;

  // The Area after changing it to this color. It stays the same if no Key of
  // that color touches it, which also goes for its own color.
  KeySet grown(KeySet area, uint8_t color) const;

  // The Keys of this color that touch the Area. None if it is its own color.
  KeySet touching(KeySet area, uint8_t color) const;

 private:
  uint8_t colors_ = 0;                  // how many
  KeySet keysOf_[MAXIMUM_COLORS] = {};  // of each color
};

// Finds the fewest presses that solve a Puzzle. Takes 19 KB, so keep it in the
// Mode and off the stack.
class FloodSolver {
 public:
  // From this Area on, or one more than the limit if it takes more than that.
  uint8_t fewestPresses(const FloodPuzzle &puzzle, KeySet area, uint8_t limit);

 private:
  // How many sets of connected Keys include a given corner. An Area is always
  // one of these.
  static const uint16_t MAXIMUM_AREAS = 5293;

  // Notes an Area, unless it was reached before.
  void reach(KeySet area);

  KeySet areas_[MAXIMUM_AREAS];  // all that were reached, in order
  uint16_t count_;               // of them
  uint32_t reached_[2048];       // one bit for each set of Keys there is
};
