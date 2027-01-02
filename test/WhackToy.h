// A toy in Whack, and a player who plays Runs with a wanted score.
#pragma once

#include <math.h>

#include "RunChecks.h"
#include "ShippedToy.h"

// What is likely to be tuned on the board, as the player is to experience it.
static const uint8_t MOLES = 160;  // in a complete Run
static const uint8_t MOLES_PER_POINT = 5;
static const uint32_t OPENING_PAUSE_MS = 1000;
static const uint32_t FIRST_INTERVAL_MS = 600;
static const uint32_t LAST_INTERVAL_MS = 115;
static const double INTERVAL_VARIATION = 0.4;  // at most, up and down
static const uint32_t FIRST_LIT_MS = 1300;
static const uint32_t LAST_LIT_MS = 650;
static const double DIMMEST_LEVEL = 0.2;
static const uint32_t LATE_MS = 100;  // for a hit after a Mole went dark
static const uint32_t REST_MS = 500;
static const uint8_t HITS_WITHOUT_TRAPS = 10;
static const double HIGHEST_TRAP_SHARE = 0.5;
static const uint8_t MAXIMUM_LIT = 9;
static const uint8_t HITS_WITHOUT_TURNS = 40;
static const double HIGHEST_TURN_SHARE = 0.2;
static const double EARLIEST_TURN = 0.35;  // of the time it stays lit
static const double LATEST_TURN = 0.65;
static const uint32_t TURN_GRACE_MS = 200;  // for a hit after a Mole turned
static const uint32_t HIT_FLASH_MS = 150;
static const uint32_t FIRST_GLOW_MS = 150;
static const uint32_t SECOND_GLOW_MS = 300;

static const Color MOLE = {0, 255, 0};
static const Color TRAP = {255, 0, 0};
static const Color GLOW = {20, 0, 0};

// Between the first and the last value, shrinking by the same share per hit.
inline uint32_t valueAfter(uint8_t hits, uint32_t first, uint32_t last) {
  const double progress = hits / (MOLES - 1.0);
  return lround(first * pow(static_cast<double>(last) / first, progress));
}
// On average.
inline uint32_t intervalAfter(uint8_t hits) {
  return valueAfter(hits, FIRST_INTERVAL_MS, LAST_INTERVAL_MS);
}
inline uint32_t litMsAfter(uint8_t hits) {
  return valueAfter(hits, FIRST_LIT_MS, LAST_LIT_MS);
}

// Powered on with Whack as the saved Mode. Unless given, its Best Score is the
// highest possible one, so that no Run brings a new one.
struct WhackToy : ShippedToy {
  explicit WhackToy(uint32_t seed, uint32_t startTime = 0,
                    uint8_t bestScore = 32)
      : ShippedToy(9, seed, startTime, bestScore) {}

  bool isMole(uint8_t index) const {
    const Color color = key(index);
    return color.g > 0 && color.r == 0 && color.b == 0;
  }
  // Tells Traps from the glow after an Escape.
  bool isTrap(uint8_t index) const {
    const Color color = key(index);
    return color.r > 2 * GLOW.r && color.g == 0 && color.b == 0;
  }
  bool isLit(uint8_t index) const { return isMole(index) || isTrap(index); }
  // Whether a Mistake has just ended the Run.
  bool isOver() const {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (!isTrap(i)) return false;
    }
    return true;
  }
  // The Mole that has dimmed the most, or KEY_COUNT if there is none.
  uint8_t dimmestMole() const {
    uint8_t dimmest = KEY_COUNT;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (!isMole(i)) continue;
      if (dimmest == KEY_COUNT || key(i).g < key(dimmest).g) dimmest = i;
    }
    return dimmest;
  }
  // Waits for a Mole if there is none, and returns the one to hit first.
  uint8_t waitForMole() {
    for (uint16_t waited = 0; waited < 20000; waited++) {
      const uint8_t mole = dimmestMole();
      if (mole != KEY_COUNT) return mole;
      wait(1);
    }
    TEST_FAIL_MESSAGE("no Mole");
    return KEY_COUNT;
  }
  // Waits until another Key lights up, and returns it.
  uint8_t waitForNextKey() {
    bool lit[KEY_COUNT];
    for (uint8_t i = 0; i < KEY_COUNT; i++) lit[i] = isLit(i);
    for (uint16_t waited = 0; waited < 3000; waited++) {
      wait(1);
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        if (isLit(i) && !lit[i]) return i;
        lit[i] = isLit(i);
      }
    }
    TEST_FAIL_MESSAGE("no Key lights up");
    return KEY_COUNT;
  }
};

// Hits this many Moles as soon as they light up.
inline void playTo(WhackToy &t, uint8_t hits) {
  for (uint8_t i = 0; i < hits; i++) t.tap(t.waitForMole());
}

// Hits Moles as soon as they light up until a Trap does, and returns it.
inline uint8_t playToATrap(WhackToy &t, uint8_t hits) {
  playTo(t, hits);
  for (uint16_t waited = 0; waited < 20000; waited++) {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (t.key(i) == TRAP) return i;  // not one that was lit before
    }
    const uint8_t mole = t.dimmestMole();
    if (mole != KEY_COUNT) {
      t.tap(mole);
      hits++;
      TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(MOLES, hits, "no Trap");
    }
    t.wait(1);
  }
  TEST_FAIL_MESSAGE("no Trap");
  return KEY_COUNT;
}

// Lets Moles go dark until the third Escape ends the Run, which is right now.
// Returns the Mole that caused it. Checks that it took this many Escapes.
inline uint8_t letEscape(WhackToy &t, uint8_t escapes = 3) {
  uint8_t latest = KEY_COUNT;
  uint8_t count = 0;
  bool wasMole[KEY_COUNT] = {};
  for (uint16_t waited = 0; !t.isOver(); waited++) {
    TEST_ASSERT_LESS_THAN_UINT16_MESSAGE(20000, waited, "the Run goes on");
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      // Those that turn into Traps do not escape.
      if (wasMole[i] && !t.isLit(i) && count < escapes) {
        latest = i;
        count++;
      }
      wasMole[i] = t.isMole(i);
    }
    t.wait(1);
  }
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(escapes, count, "Escapes");
  return latest;
}

// Plays a Run that ends after this many hits, and waits until the toy has
// finished showing the Mistake.
inline void playToScore(WhackToy &t, uint8_t score) {
  playTo(t, score * MOLES_PER_POINT);
  letEscape(t);
  t.wait(MISTAKE_DISPLAY_MS);
}

// Hits all Moles of a Run, and returns the Key of the last one.
inline uint8_t playToTheEnd(WhackToy &t) {
  playTo(t, MOLES - 1);
  const uint8_t last = t.waitForMole();
  t.tap(last);
  return last;
}
