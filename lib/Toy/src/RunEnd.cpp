#include "RunEnd.h"

#include <math.h>

#include "Brightness.h"
#include "Rainbow.h"
#include "Ripple.h"

static const Color MISTAKE_COLOR = {RunEnd::MISTAKE_FLASH_BRIGHTNESS, 0, 0};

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

void RunEnd::drawScore(Frame &frame, uint32_t elapsed, uint8_t score) {
  if (score > KEY_COUNT) {
    const Color white = {BRIGHT_WHITE, BRIGHT_WHITE, BRIGHT_WHITE};
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      frame.keys[key] = key < score - KEY_COUNT ? white : keyColor(key);
    }
    return;
  }
  const float progress = static_cast<float>(elapsed % PULSE_MS) / PULSE_MS;
  // From 0 to 1 and back.
  const float swell = (1 - cosf(progress * 2 * HALF_TURN)) / 2;
  const uint8_t level = lroundf(
      PULSE_MINIMUM_BRIGHTNESS +
      swell * (PULSE_MAXIMUM_BRIGHTNESS - PULSE_MINIMUM_BRIGHTNESS));
  const Color pulse = {level, level, level};
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    frame.keys[key] = key < score ? keyColor(key) : pulse;
  }
}
