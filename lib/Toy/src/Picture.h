#pragma once

#include <stdint.h>

#include "Frame.h"

// What the player has painted in Paint.
struct Picture {
  static const uint8_t DARK = 0;
  static const uint8_t COLORS = 8;  // numbered from 1, in the order of Paint

  uint8_t keys[KEY_COUNT];  // for each Key the number of its color, or DARK

  bool isEmpty() const {
    for (uint8_t color : keys) {
      if (color != DARK) return false;
    }
    return true;
  }
};
