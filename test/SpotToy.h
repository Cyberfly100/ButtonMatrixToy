// A toy in Spot, and a player who plays Runs with a wanted score.
#pragma once

#include "RunChecks.h"
#include "ShippedToy.h"

static const uint8_t SPOT = 4;  // its number as a Mode

// Powered on with Spot as the saved Mode. Unless given, its Best Score is the
// highest possible one, so that no Run brings a new one.
struct SpotToy : ShippedToy {
  explicit SpotToy(uint32_t seed, uint32_t startTime = 0,
                   uint8_t bestScore = 32)
      : ShippedToy(SPOT, seed, startTime, bestScore) {}

  // The color that all Keys show, which this checks.
  Color commonColor() const {
    for (uint8_t i = 1; i < KEY_COUNT; i++) assertColor(key(0), key(i));
    return key(0);
  }
  // The only Key that shows a color, which this checks.
  uint8_t onlyKeyShowing(const Color &color) const {
    uint8_t found = KEY_COUNT;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (key(i) != color) continue;
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, found, "a second Target");
      found = i;
    }
    TEST_ASSERT_TRUE_MESSAGE(found != KEY_COUNT, "no Target");
    return found;
  }
};

// What the player learns from watching the toy until the choices appear.
struct Turn {
  Color target;
  uint8_t key;  // the one that shows the Target
};

// Watches from the dark pause before a Target until the choices appear.
inline Turn watch(SpotToy &t) {
  for (uint16_t waited = 0; t.isDark(); waited++) {
    TEST_ASSERT_LESS_THAN_UINT16_MESSAGE(2000, waited, "no Target");
    t.wait(1);
  }
  const Color target = t.commonColor();
  t.wait(1000);
  TEST_ASSERT_TRUE_MESSAGE(t.isDark(), "no dark gap");
  t.wait(500);
  return {target, t.onlyKeyShowing(target)};
}

// Presses the Target, and waits until the next one is due.
inline void find(SpotToy &t, const Turn &turn) {
  t.tap(turn.key);
  t.wait(1000);
}

// Finds this many Targets, and returns the turn after them.
inline Turn playTo(SpotToy &t, uint8_t found) {
  for (uint8_t i = 0; i < found; i++) find(t, watch(t));
  return watch(t);
}

// Plays a Run that ends in a Mistake after this many Targets, and waits until
// the toy has finished showing it.
inline void playToScore(SpotToy &t, uint8_t score) {
  t.tap(otherKey(playTo(t, score).key));
  t.wait(MISTAKE_DISPLAY_MS);
}

// Finds all 32 Targets, and returns the Key of the last one.
inline uint8_t playToTheEnd(SpotToy &t) {
  const Turn last = playTo(t, 31);
  t.tap(last.key);
  return last.key;
}
