#pragma once

#include "Mode.h"

// What a Mode shows once a Run is over: the Mistake or the celebration, and
// then the score screen until a Key is pressed. `Run` plays all of it in order;
// these are its parts, for Modes that only need one of them. Everything is
// drawn over the whole frame except for the celebration. `elapsed` is the time
// in milliseconds since that part began.
namespace RunEnd {

// A Mistake flashes the grid red, and then the correct Key blinks.
static const uint32_t MISTAKE_FLASH_MS = 500;
static const uint8_t MISTAKE_FLASH_BRIGHTNESS = 150;  // of 255
static const uint32_t BLINK_MS = 500;                 // lit for the first half
static const uint8_t BLINKS = 3;
static const uint32_t MISTAKE_MS = MISTAKE_FLASH_MS + BLINKS * BLINK_MS;

// Plays when a Run is completed without a Mistake.
static const uint32_t CELEBRATION_MS = 3000;

// The Keys beyond the score pulse dim white.
static const uint32_t PULSE_MS = 2000;
static const uint8_t PULSE_MINIMUM_BRIGHTNESS = 5;   // of 255
static const uint8_t PULSE_MAXIMUM_BRIGHTNESS = 40;  // of 255
// The Keys that count a score above 16 change color together. They run through
// the whole rainbow in this time.
static const uint32_t COLOR_CYCLE_MS = 3000;
// Of white flashes. Outshines the rainbow colors, but white at full brightness
// on every Key would draw about 1 A.
static const uint8_t BRIGHT_WHITE = 120;  // of 255
static const Color WHITE = {BRIGHT_WHITE, BRIGHT_WHITE, BRIGHT_WHITE};
// Higher scores do not fit on the Keys.
static const uint8_t HIGHEST_SCORE = 2 * KEY_COUNT;

// A new Best Score counts up Key by Key from a dark grid, and then flashes.
static const uint32_t COUNT_UP_MS = 1500;
static const uint32_t COUNT_UP_FLASH_MS = 500;
static const uint32_t NEW_BEST_SCORE_MS = COUNT_UP_MS + COUNT_UP_FLASH_MS;
// The Key of the Best Score looks as usual for just as long in between.
static const uint32_t BEST_SCORE_BLINK_MS = 500;

// `correct` is the Key that blinks, in the given color.
void drawMistake(Frame &frame, uint32_t elapsed, uint8_t correct,
                 const Color &color);

// A big rainbow that spreads from a Key. Other Keys are left as they are.
void drawCelebration(Frame &frame, uint32_t elapsed, uint8_t center);

// Up to 16, lights that many Keys in their rainbow colors. From 17 on, all Keys
// are lit, and those that change color count the part above 16. The Key of the
// Best Score blinks as it would look as the last one of that score, or dark if
// it looks like that already. A new Best Score counts up first.
void drawScoreScreen(ModeContext &context, uint32_t elapsed, uint8_t score);

}  // namespace RunEnd
