// A toy in Memory, and a player who never forgets.
#pragma once

#include <algorithm>

#include "PanelChecks.h"
#include "ShippedToy.h"

static const uint8_t MEMORY = 6;  // its number as a Mode

// Powered on with Memory as the saved Mode. Unless given, its Best Score is the
// highest possible one, so that no Run brings a new one.
struct MemoryToy : ShippedToy {
  explicit MemoryToy(uint32_t seed, uint32_t startTime = 0,
                     uint8_t bestScore = 16)
      : ShippedToy(MEMORY, seed, startTime, bestScore) {}
};

// Learns a new Panel by pressing every Key once. As a Key is only matched once
// it is pressed, none is dark before its turn.
inline Look explore(MemoryToy &t) {
  Color seen[KEY_COUNT];
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    t.settle();
    t.tap(key);
    seen[key] = t.key(key);
  }
  return Look(seen);
}

// The first Panel that a toy with this seed shows, learned from another one.
inline Look firstPanel(uint32_t seed) {
  MemoryToy other(seed);
  return explore(other);
}

// A player who never forgets, and who knows no more than what was shown.
inline void playPerfectly(HandheldToy &t, uint32_t order) {
  Color seen[KEY_COUNT] = {};  // OFF for a Key not seen yet
  uint8_t left[KEY_COUNT];     // the Keys in play, in the order of trying them
  for (uint8_t i = 0; i < KEY_COUNT; i++) left[i] = (i * 5 + order) % KEY_COUNT;
  uint8_t count = KEY_COUNT;

  const auto reveal = [&](uint8_t key) {
    t.tap(key);
    seen[key] = t.key(key);
  };
  const auto take = [&](uint8_t a, uint8_t b) {
    uint8_t *const end = std::remove_if(
        left, left + count, [&](uint8_t key) { return key == a || key == b; });
    count = end - left;
  };
  // A Key in play that was seen with the same color, or KEY_COUNT.
  const auto knownPartner = [&](uint8_t key) -> uint8_t {
    for (uint8_t i = 0; i < count; i++) {
      if (left[i] != key && seen[left[i]] == seen[key]) return left[i];
    }
    return KEY_COUNT;
  };
  const auto nextUnseen = [&]() -> uint8_t {
    for (uint8_t i = 0; i < count; i++) {
      if (seen[left[i]] == OFF) return left[i];
    }
    return KEY_COUNT;
  };

  while (count > 2) {
    t.settle();
    t.settle();
    uint8_t first = KEY_COUNT;
    for (uint8_t i = 0; i < count && first == KEY_COUNT; i++) {
      const uint8_t key = left[i];
      if (seen[key] != OFF && knownPartner(key) != KEY_COUNT) first = key;
    }
    if (first == KEY_COUNT) first = nextUnseen();
    reveal(first);
    uint8_t second = knownPartner(first);
    if (second == KEY_COUNT) second = nextUnseen();
    reveal(second);
    if (seen[first] == seen[second]) take(first, second);
  }
  t.settle();
  t.settle();
  t.tap(left[0]);
  t.tap(left[1]);
  t.wait(RIPPLE_MS);
}
