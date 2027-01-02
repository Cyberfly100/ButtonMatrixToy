// What the tests of Flood share: a toy that plays it, reading a Puzzle from
// what is shown, and the tests' own idea of the rule and of Shortest Solutions.
#pragma once

#include <map>
#include <vector>

#include "PerceivedColor.h"
#include "RainbowRippleCheck.h"
#include "ShippedToy.h"

static const uint8_t FLOOD = 11;  // its number as a Mode

static const uint32_t BREATH_MS = 1500;
static const uint32_t SPREAD_MS = 250;
static const uint32_t NO_EFFECT_MS = 150;  // how long the pressed Key is dark
static const uint32_t STILL_MS = 300;
static const uint32_t HINT_AFTER_MS = 30000;
static const uint32_t HINT_BREATH_MS = 1500;
static const uint32_t GREEN_MS = 500;
static const uint32_t PAUSE_MS = 500;
// From the last press of a Shortest Solution until the next Puzzle appears.
static const uint32_t NEXT_PUZZLE_AFTER_MS =
    SPREAD_MS + STILL_MS + RIPPLE_MS + PAUSE_MS;
// The same for a Puzzle that was solved with a detour.
static const uint32_t SECOND_TRY_AFTER_MS =
    SPREAD_MS + STILL_MS + GREEN_MS + PAUSE_MS;

// How many colors a Puzzle has, and the fewest and most presses that its
// Shortest Solution may take.
struct Difficulty {
  uint8_t colors;
  uint8_t fewest;
  uint8_t most;
};
// Of two Puzzles each, and the last one of all that follow.
static const Difficulty DIFFICULTIES[] = {{3, 3, 3}, {3, 4, 4}, {4, 5, 5},
                                          {5, 6, 6}, {6, 7, 7}, {6, 7, 8}};

inline Difficulty difficultyAfter(uint8_t solved) {
  return DIFFICULTIES[std::min(solved / 2, 5)];
}

// Any number of Keys, with one bit per Key.
typedef uint16_t Keys;
static const Keys ALL = 0xFFFF;

inline bool has(Keys keys, uint8_t key) { return keys >> key & 1; }

// A grid as the player sees it. The Area has the color of any of its Keys.
struct Grid {
  Color colors[KEY_COUNT];
  Keys area;

  Color areaColor() const {
    uint8_t key = 0;
    while (!has(area, key)) key++;
    return colors[key];
  }

  // Whether a Key has this color and lies outside the Area, but next to it.
  bool touches(uint8_t key, const Color &color) const {
    if (has(area, key) || colors[key] != color) return false;
    for (uint8_t other = 0; other < KEY_COUNT; other++) {
      if (has(area, other) && distanceSquared(key, other) == 1) return true;
    }
    return false;
  }

  // Does what a press of this Key does, and returns whether it counts.
  bool press(uint8_t pressed) {
    const Color color = colors[pressed];
    bool counts = false;
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if (!touches(key, color)) continue;
      area |= 1 << key;
      counts = true;
      key = -1;  // others may touch it now, so look at all again
    }
    for (uint8_t key = 0; counts && key < KEY_COUNT; key++) {
      if (has(area, key)) colors[key] = color;
    }
    return counts;
  }

  // All different ones that are shown.
  std::vector<Color> palette() const {
    std::vector<Color> result;
    for (const Color &color : colors) {
      if (std::find(result.begin(), result.end(), color) == result.end()) {
        result.push_back(color);
      }
    }
    return result;
  }

  // The Keys of a Shortest Solution in order, none of which is in the Area when
  // it is pressed.
  std::vector<uint8_t> solution() const {
    std::vector<uint8_t> keys;
    if (area == ALL) return keys;
    std::map<Keys, std::pair<Keys, uint8_t>> cameFrom;  // the press before
    std::vector<Grid> reached = {*this};
    for (size_t i = 0;; i++) {
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        const Grid from = reached[i];
        if (!from.touches(key, from.colors[key])) continue;
        Grid next = from;
        next.press(key);
        if (cameFrom.count(next.area)) continue;
        cameFrom[next.area] = {from.area, key};
        if (next.area == ALL) {
          for (Keys at = ALL; at != area; at = cameFrom[at].first) {
            keys.insert(keys.begin(), cameFrom[at].second);
          }
          return keys;
        }
        reached.push_back(next);
      }
    }
  }
};

// Powered on with Flood as the saved Mode.
struct FloodToy : ShippedToy {
  explicit FloodToy(uint32_t seed, uint32_t startTime = 0)
      : ShippedToy(FLOOD, seed, startTime) {}

  // Reads a Puzzle that has just appeared. This takes half a breath, after
  // which the Area is at its darkest.
  Grid read() {
    Grid grid = {};
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      grid.colors[i] = key(i);
      rainbowPosition(key(i));  // which checks that it is at full strength
    }
    wait(BREATH_MS / 2);
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (key(i) != grid.colors[i]) grid.area |= 1 << i;
    }
    TEST_ASSERT_TRUE_MESSAGE(grid.area != 0, "no Area");
    return grid;
  }

  // Presses these Keys in order, and returns the last one. Lets each settle, as
  // tapping all corners at once would open the Menu.
  uint8_t pressAll(const std::vector<uint8_t> &keys) {
    for (size_t i = 0; i < keys.size(); i++) {
      if (i > 0) settle();
      tap(keys[i]);
    }
    return keys.back();
  }

  // Solves this many Puzzles with the fewest presses. Starts when the first has
  // just appeared, and ends when the one after them has.
  void playOn(uint8_t puzzles) {
    for (uint8_t i = 0; i < puzzles; i++) {
      pressAll(read().solution());
      wait(NEXT_PUZZLE_AFTER_MS);
    }
  }
};

// How bright the Area is, from 0 to 1, this long after its breath began.
inline double breathLevel(uint32_t elapsed) {
  return 0.1 + 0.9 * (1 + cos(elapsed % BREATH_MS * 2 * M_PI / BREATH_MS)) / 2;
}

// Checks that a grid is shown, with the Area at a brightness from 0 to 1.
inline void checkGrid(const FloodToy &t, const Grid &grid, double level) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (has(grid.area, key)) {
      TEST_ASSERT_TRUE_MESSAGE(
          fabs(brightness(grid.colors[key], t.key(key)) - level) < 0.01,
          "the Area does not breathe as it should");
    } else {
      assertColor(grid.colors[key], t.key(key));
    }
  }
}
