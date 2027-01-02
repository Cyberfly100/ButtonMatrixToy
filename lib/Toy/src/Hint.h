#pragma once

#include "Brightness.h"
#include "Frame.h"

// A Hint appears after this long without a press, or after the Puzzle appeared.
static const uint32_t HINT_AFTER_MS = 30000;
static const uint32_t HINT_BREATH_MS = 1500;

// Lets the Key of a Hint breathe between its own look, which has to be drawn
// already, and white. `elapsed` is the time since the Hint appeared.
inline void drawHint(Frame &frame, uint32_t elapsed, uint8_t key,
                     const Color &white) {
  Color &color = frame.keys[key];
  color = mixed(white, color, breath(elapsed, HINT_BREATH_MS, 0));
}
