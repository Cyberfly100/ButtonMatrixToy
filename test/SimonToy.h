// A toy in Simon, and a player who plays Runs with a wanted score.
#pragma once

#include <vector>

#include "RunChecks.h"
#include "ShippedToy.h"

static const uint8_t SIMON = 3;  // its number as a Mode

typedef std::vector<uint8_t> Keys;

// Powered on with Simon as the saved Mode. Unless given, its Best Score is the
// highest possible one, so that no Run brings a new one.
struct SimonToy : ShippedToy {
  explicit SimonToy(uint32_t seed, uint32_t startTime = 0,
                    uint8_t bestScore = 32)
      : ShippedToy(SIMON, seed, startTime, bestScore) {}

  // Watches Playback until this many Keys have lit up and gone dark again, and
  // returns them. What is still lit from Recall is not counted.
  Keys watch(uint8_t length) {
    for (uint16_t waited = 0; !isDark(); waited++) {
      TEST_ASSERT_LESS_THAN_UINT16_MESSAGE(2000, waited, "never dark");
      wait(1);
    }
    Keys seen;
    while (seen.size() < length) {
      for (uint16_t waited = 0; isDark(); waited++) {
        TEST_ASSERT_LESS_THAN_UINT16_MESSAGE(2000, waited, "no Playback");
        wait(1);
      }
      seen.push_back(litKey());
      while (!isDark()) {
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(seen.back(), litKey(), "no dark gap");
        wait(1);
      }
    }
    return seen;
  }
  // Presses a Key that has to be the next one of the Sequence, and waits until
  // it could be pressed again.
  void pressCorrectly(uint8_t correct) {
    tap(correct);
    assertColor(GRADIENT[correct], key(correct));
    settle();  // the press, and then the release
    settle();
  }
  // Repeats a Sequence of which Playback has just ended.
  void recall(const Keys &sequence) {
    for (uint8_t correct : sequence) pressCorrectly(correct);
  }
};

// Plays a Run that ends in a Mistake after this many completed Sequences, and
// waits until the toy has finished showing it.
inline void playToScore(SimonToy &t, uint8_t score) {
  for (uint8_t length = 1; length <= score; length++) {
    t.recall(t.watch(length));
  }
  const uint8_t first = t.watch(score + 1)[0];
  t.tap(otherKey(first));
  t.wait(MISTAKE_DISPLAY_MS);
}

// Completes a whole Run, and returns its last Key, which is the only one still
// lit.
inline uint8_t playToTheEnd(SimonToy &t) {
  for (uint8_t length = 1; length < 32; length++) t.recall(t.watch(length));
  const Keys sequence = t.watch(32);
  for (uint8_t i = 0; i < 31; i++) t.pressCorrectly(sequence[i]);
  t.wait(300);
  t.tap(sequence[31]);
  return sequence[31];
}
