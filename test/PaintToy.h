// What the tests of Paint share: a toy that plays it, and its colors as they
// are shown.
#pragma once

#include "ShippedToy.h"

static const uint8_t PAINT = 12;  // its number as a Mode
static const uint8_t PAINT_COLORS = 8;
// How long a Key is held until it goes dark, and a single one until the Picture
// is cleared.
static const uint32_t ERASE_MS = 500;
static const uint32_t CLEAR_MS = 3000;
// In the order in which presses step through them.
enum { RED, ORANGE, YELLOW, GREEN, TURQUOISE, BLUE, VIOLET, WHITE_PAINT };

// Nothing saved except for Paint as the Mode and this Picture.
inline Settings savedPicture(const Picture &picture) {
  Settings saved = onlySaved(PAINT);
  saved.picture = picture;
  return saved;
}

// Powered on with Paint as the saved Mode.
struct PaintToy : ShippedToy {
  explicit PaintToy(uint32_t startTime = 0) : ShippedToy(PAINT, 0, startTime) {}

  // Presses and releases a Key this many times, and lets it settle each time.
  void paint(uint8_t key, uint8_t presses = 1) {
    for (uint8_t i = 0; i < presses; i++) {
      press(key);
      settle();
      release(key);
      settle();
    }
  }
};

// One of the eight colors, by its place in the order. Read from a toy, as the
// colors may be tuned.
inline Color paintColor(uint8_t place) {
  PaintToy t;
  t.paint(5, place + 1);
  return t.key(5);
}
