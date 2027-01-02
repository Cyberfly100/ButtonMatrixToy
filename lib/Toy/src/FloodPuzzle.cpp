#include "FloodPuzzle.h"

#include <string.h>

// The Keys right above, below, left and right of these, and maybe some of these
// too. Works on all at once, as the search needs this for thousands of Areas.
static KeySet nextTo(KeySet keys) {
  static_assert(KEYS_PER_SIDE == 4, "The masks are for four columns");
  const KeySet notInLastColumn = 0x7777;
  const KeySet notInFirstColumn = 0xEEEE;
  return keys << KEYS_PER_SIDE | keys >> KEYS_PER_SIDE |
         (keys & notInLastColumn) << 1 | (keys & notInFirstColumn) >> 1;
}

void FloodPuzzle::fill(uint8_t colors, RandomSource &random) {
  colors_ = colors;
  for (KeySet &keys : keysOf_) keys = 0;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    keysOf_[random.below(colors)] |= keyBit(key);
  }
}

bool FloodPuzzle::hasEveryColor() const {
  for (uint8_t color = 0; color < colors_; color++) {
    if (keysOf_[color] == 0) return false;
  }
  return true;
}

uint8_t FloodPuzzle::colorOf(uint8_t key) const {
  uint8_t color = 0;
  while (!(keysOf_[color] & keyBit(key))) color++;
  return color;
}

KeySet FloodPuzzle::startingArea(uint8_t corner) const {
  return grown(keyBit(corner), colorOf(corner));
}

KeySet FloodPuzzle::grown(KeySet area, uint8_t color) const {
  while (true) {
    const KeySet larger = area | (nextTo(area) & keysOf_[color]);
    if (larger == area) return area;
    area = larger;
  }
}

KeySet FloodPuzzle::touching(KeySet area, uint8_t color) const {
  return nextTo(area) & keysOf_[color] & ~area;
}

// Goes on from all Areas that take some number of presses to all that take one
// more.
uint8_t FloodSolver::fewestPresses(const FloodPuzzle &puzzle, KeySet area,
                                   uint8_t limit) {
  if (area == WHOLE_GRID) return 0;
  memset(reached_, 0, sizeof(reached_));
  count_ = 0;
  reach(area);
  uint16_t next = 0;
  for (uint8_t presses = 1; presses <= limit; presses++) {
    for (const uint16_t end = count_; next < end; next++) {
      for (uint8_t color = 0; color < puzzle.colors(); color++) {
        const KeySet grown = puzzle.grown(areas_[next], color);
        if (grown == WHOLE_GRID) return presses;
        reach(grown);
      }
    }
  }
  return limit + 1;
}

void FloodSolver::reach(KeySet area) {
  uint32_t &word = reached_[area / 32];
  const uint32_t bit = 1UL << (area % 32);
  if (word & bit) return;
  word |= bit;
  areas_[count_++] = area;
}
