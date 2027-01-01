#pragma once

#include <stdint.h>

static const uint8_t KEY_COUNT = 16;
static const uint8_t SIDE = 4;  // Keys per row and per column

struct Color {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

inline bool operator==(const Color &a, const Color &b) {
  return a.r == b.r && a.g == b.g && a.b == b.b;
}
inline bool operator!=(const Color &a, const Color &b) { return !(a == b); }

static const Color OFF = {0, 0, 0};

// The colors of all Keys, indexed 0 to 15 from the top left, row by row.
struct Frame {
  Color keys[KEY_COUNT];

  void clear() {
    for (Color &key : keys) key = OFF;
  }
};
