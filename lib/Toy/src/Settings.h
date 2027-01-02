#pragma once

#include <stdint.h>

#include "Picture.h"

// What the toy remembers through power loss.
struct Settings {
  // Stands for the absence of a Mode number, as those start at 1.
  static const uint8_t NO_MODE = 0;
  // Stands for the absence of a level, and means full Brightness.
  static const uint8_t NO_BRIGHTNESS = 0;
  // The levels of Brightness, numbered from 1. The last one is the brightest.
  static const uint8_t BRIGHTNESS_LEVELS = 4;
  // One for each Mode there is. The saved format has room for more.
  static const uint8_t BEST_SCORES = 12;

  uint8_t mode;        // its number, or NO_MODE
  uint8_t brightness;  // the level, or NO_BRIGHTNESS
  // Of each Mode in order. 0 if it has none, be it yet or because it keeps no
  // score.
  uint8_t bestScores[BEST_SCORES];
  Picture picture;  // colors that do not exist count as dark

  // Decides what is unsaved, so it has to compare every part.
  bool operator==(const Settings &other) const {
    for (uint8_t i = 0; i < BEST_SCORES; i++) {
      if (bestScores[i] != other.bestScores[i]) return false;
    }
    return mode == other.mode && brightness == other.brightness &&
           picture == other.picture;
  }
};

// As before anything was saved: NO_MODE, NO_BRIGHTNESS, no Best Scores and an
// empty Picture.
static const Settings NOTHING_SAVED = {};
