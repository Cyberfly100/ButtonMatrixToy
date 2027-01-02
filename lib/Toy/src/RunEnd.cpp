#include "RunEnd.h"

#include <math.h>

#include "Brightness.h"
#include "Rainbow.h"
#include "Ripple.h"

static const Color MISTAKE_COLOR = {RunEnd::MISTAKE_FLASH_BRIGHTNESS, 0, 0};
static const Color WHITE = {RunEnd::BRIGHT_WHITE, RunEnd::BRIGHT_WHITE,
                            RunEnd::BRIGHT_WHITE};

// The celebration is a ring wide enough to fill the grid for a while, holding
// several rainbows. Even then it draws no more than a full grid in rainbow
// colors, as each of them is only as bright as a single full channel.
static const float CELEBRATION_WIDTH = 10.0f;
static const uint8_t CELEBRATION_RAINBOWS = 4;
// How sharply the ring of the celebration starts and ends; higher is sharper.
static const float CELEBRATION_EDGE = 4.0f;

static Color celebrationColor(float behind) {
  const uint16_t position = behind * CELEBRATION_RAINBOWS * 255;
  const float level = fminf(1, CELEBRATION_EDGE * sinf(behind * HALF_TURN));
  return scaled(rainbow(position % 255), level);
}

void RunEnd::drawMistake(Frame &frame, uint32_t elapsed, uint8_t correct,
                         const Color &color) {
  frame.clear();
  if (elapsed < MISTAKE_FLASH_MS) {
    // Dark at its end, so that the correct Key stands out from it.
    const float progress = static_cast<float>(elapsed) / MISTAKE_FLASH_MS;
    const Color flash = scaled(MISTAKE_COLOR, 1 - progress);
    for (Color &key : frame.keys) key = flash;
  } else if ((elapsed - MISTAKE_FLASH_MS) % BLINK_MS < BLINK_MS / 2) {
    frame.keys[correct] = color;
  }
}

void RunEnd::drawCelebration(Frame &frame, uint32_t elapsed, uint8_t center) {
  const float progress = static_cast<float>(elapsed) / CELEBRATION_MS;
  drawRing(frame, center, progress, CELEBRATION_WIDTH, celebrationColor);
}

// Of the Keys that count a score above 16. They share it, so that they stand
// out as a group from the Keys in their own colors.
static Color changingColor(uint32_t elapsed) {
  return rainbow(elapsed % RunEnd::COLOR_CYCLE_MS * RAINBOW_COLORS /
                 RunEnd::COLOR_CYCLE_MS);
}

static void drawScore(Frame &frame, uint32_t elapsed, uint8_t score) {
  if (score > KEY_COUNT) {
    const Color changing = changingColor(elapsed);
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      frame.keys[key] = key < score - KEY_COUNT ? changing : keyColor(key);
    }
    return;
  }
  const float progress =
      static_cast<float>(elapsed % RunEnd::PULSE_MS) / RunEnd::PULSE_MS;
  // From 0 to 1 and back.
  const float swell = (1 - cosf(progress * 2 * HALF_TURN)) / 2;
  const uint8_t range =
      RunEnd::PULSE_MAXIMUM_BRIGHTNESS - RunEnd::PULSE_MINIMUM_BRIGHTNESS;
  const uint8_t level =
      lroundf(RunEnd::PULSE_MINIMUM_BRIGHTNESS + swell * range);
  const Color pulse = {level, level, level};
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    frame.keys[key] = key < score ? keyColor(key) : pulse;
  }
}

static void drawBestScoreBlink(Frame &frame, uint32_t elapsed, uint8_t score,
                               uint8_t best) {
  if (best == 0) return;
  if (elapsed % (2 * RunEnd::BEST_SCORE_BLINK_MS) >=
      RunEnd::BEST_SCORE_BLINK_MS) {
    return;
  }
  const uint8_t last = best - 1;
  Color &key = frame.keys[last % KEY_COUNT];
  if (score == best) {
    key = OFF;
  } else {
    key = last < KEY_COUNT ? keyColor(last) : changingColor(elapsed);
  }
}

// The colors are those of the score screen.
static void drawCountUp(Frame &frame, uint32_t elapsed, uint8_t score) {
  // The grid is dark for as long as each point takes to follow.
  const uint8_t points = elapsed * (score + 1) / RunEnd::COUNT_UP_MS;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (key + KEY_COUNT < points) {
      frame.keys[key] = changingColor(elapsed);
    } else {
      frame.keys[key] = key < points ? keyColor(key) : OFF;
    }
  }
}

static void drawCountUpFlash(Frame &frame, uint8_t score) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    frame.keys[key] = key < score ? WHITE : OFF;
  }
}

void RunEnd::drawScoreScreen(ModeContext &context, uint32_t elapsed,
                             uint8_t score) {
  if (context.bestScore.isNew()) {
    if (elapsed < COUNT_UP_MS) {
      drawCountUp(context.frame, elapsed, score);
      return;
    }
    if (elapsed < NEW_BEST_SCORE_MS) {
      drawCountUpFlash(context.frame, score);
      return;
    }
    elapsed -= NEW_BEST_SCORE_MS;
  }
  drawScore(context.frame, elapsed, score);
  drawBestScoreBlink(context.frame, elapsed, score, context.bestScore.value());
}
