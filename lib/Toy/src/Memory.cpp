#include "Memory.h"

#include <math.h>

#include "Brightness.h"
#include "Rainbow.h"
#include "Ripple.h"

static const Color MISTAKE_COLOR = {Memory::MISTAKE_FLASH_BRIGHTNESS, 0, 0};

// How many Keys wide the ring of the ripple is.
static const float RIPPLE_WIDTH = 2.5f;

// The celebration is a ring wide enough to fill the grid for a while, holding
// several rainbows. Even then it draws no more than a full grid in rainbow
// colors, as each of them is only as bright as a single full channel.
static const float CELEBRATION_WIDTH = 10.0f;
static const uint8_t CELEBRATION_RAINBOWS = 4;
// How sharply the ring of the celebration starts and ends; higher is sharper.
static const float CELEBRATION_EDGE = 4.0f;

static const float HALF_TURN = 3.14159265f;  // in radians

// The ring of the ripple is brightest in its middle.
static Color rippleColor(float behind) {
  return scaled({0, 255, 0}, sinf(behind * HALF_TURN));
}

static Color celebrationColor(float behind) {
  const uint16_t position = behind * CELEBRATION_RAINBOWS * 255;
  const float level = fminf(1, CELEBRATION_EDGE * sinf(behind * HALF_TURN));
  return scaled(rainbow(position % 255), level);
}

// Both colors at once, without getting brighter than the brighter one.
static Color combined(const Color &a, const Color &b) {
  return {a.r > b.r ? a.r : b.r, a.g > b.g ? a.g : b.g, a.b > b.b ? a.b : b.b};
}

void Memory::start(ModeContext &context) { startRun(context); }

void Memory::startRun(ModeContext &context) {
  phase_ = Phase::OPENING_PAUSE;
  phaseStartedAt_ = context.now;
  length_ = 0;
  addKey(context.random);
  stepMs_ = STARTING_STEP_MS;
  score_ = 0;
  for (bool &fading : fading_) fading = false;
}

void Memory::update(ModeContext &context) {
  endTimedPhases(context);
  draw(context);
}

void Memory::keyPressed(uint8_t key, ModeContext &context) {
  endTimedPhases(context);
  if (phase_ == Phase::RECALL) {
    recall(key, context);
  } else if (phase_ == Phase::WAITING) {
    startRun(context);
  }
  draw(context);
}

void Memory::recall(uint8_t key, ModeContext &context) {
  if (key != sequence_[recalled_]) {
    phase_ = Phase::MISTAKE;
    phaseStartedAt_ = context.now;
    return;
  }
  fading_[key] = true;
  pressedAt_[key] = context.now;
  recalled_++;
  if (recalled_ < length_) return;
  score_ = length_;
  phase_ = length_ == LONGEST_SEQUENCE ? Phase::CELEBRATION : Phase::RIPPLE;
  phaseStartedAt_ = context.now;
}

bool Memory::isUntimed() const {
  return phase_ == Phase::RECALL || phase_ == Phase::WAITING;
}

uint32_t Memory::phaseDuration() const {
  switch (phase_) {
    case Phase::OPENING_PAUSE:
      return OPENING_PAUSE_MS;
    case Phase::PLAYBACK:
      return (length_ - 1) * stepMs_ + litMs();  // without the last gap
    case Phase::RIPPLE:
      return RIPPLE_MS;
    case Phase::COMPLETED_PAUSE:
      return COMPLETED_PAUSE_MS;
    case Phase::CELEBRATION:
      return CELEBRATION_MS;
    case Phase::MISTAKE:
      return MISTAKE_FLASH_MS + BLINKS * BLINK_MS;
    default:
      return 0;  // not timed
  }
}

uint32_t Memory::litMs() const { return stepMs_ * LIT_PERCENT / 100; }

void Memory::endTimedPhases(ModeContext &context) {
  while (!isUntimed()) {
    const uint32_t duration = phaseDuration();
    if (context.now - phaseStartedAt_ < duration) return;
    // Counted from when the phase was due to end, so that late updates do not
    // add up.
    phaseStartedAt_ += duration;
    startNextPhase(context);
  }
}

void Memory::startNextPhase(ModeContext &context) {
  switch (phase_) {
    case Phase::OPENING_PAUSE:
      phase_ = Phase::PLAYBACK;
      break;
    case Phase::PLAYBACK:
      phase_ = Phase::RECALL;
      recalled_ = 0;
      break;
    case Phase::RIPPLE:
      phase_ = Phase::COMPLETED_PAUSE;
      break;
    case Phase::COMPLETED_PAUSE:
      addKey(context.random);
      speedUp();
      phase_ = Phase::PLAYBACK;
      break;
    case Phase::CELEBRATION:
    case Phase::MISTAKE:
      phase_ = Phase::WAITING;
      break;
    default:
      break;  // not timed
  }
}

// Adds a random Key, but never the same one three times in a row.
void Memory::addKey(RandomSource &random) {
  const bool repeated =
      length_ >= 2 && sequence_[length_ - 1] == sequence_[length_ - 2];
  uint8_t key = random.below(repeated ? KEY_COUNT - 1 : KEY_COUNT);
  // Skips the repeated Key, so that all others stay equally likely.
  if (repeated && key >= sequence_[length_ - 1]) key++;
  sequence_[length_] = key;
  length_++;
}

void Memory::speedUp() {
  // Rounded to the nearest millisecond.
  stepMs_ = (stepMs_ * (100 - SPEED_UP_PERCENT) + 50) / 100;
  if (stepMs_ < MINIMUM_STEP_MS) stepMs_ = MINIMUM_STEP_MS;
}

void Memory::draw(ModeContext &context) {
  context.frame.clear();
  if (phase_ == Phase::PLAYBACK) {
    drawPlayback(context);
  } else if (phase_ == Phase::MISTAKE) {
    drawMistake(context);
  } else if (phase_ == Phase::WAITING) {
    drawScore(context);
  } else {
    if (phase_ == Phase::RIPPLE) drawRipple(context);
    if (phase_ == Phase::CELEBRATION) drawCelebration(context);
    drawPresses(context);
  }
}

void Memory::drawPlayback(ModeContext &context) const {
  const uint32_t elapsed = context.now - phaseStartedAt_;
  const uint32_t stepElapsed = elapsed % stepMs_;
  if (stepElapsed >= litMs()) return;
  const float progress = static_cast<float>(stepElapsed) / litMs();
  const uint8_t key = sequence_[elapsed / stepMs_];
  context.frame.keys[key] = scaled(keyColor(key), sinf(progress * HALF_TURN));
}

void Memory::drawRipple(ModeContext &context) const {
  const float progress =
      static_cast<float>(context.now - phaseStartedAt_) / RIPPLE_MS;
  drawRing(context.frame, sequence_[length_ - 1], progress, RIPPLE_WIDTH,
           rippleColor);
}

void Memory::drawCelebration(ModeContext &context) const {
  const float progress =
      static_cast<float>(context.now - phaseStartedAt_) / CELEBRATION_MS;
  drawRing(context.frame, sequence_[length_ - 1], progress, CELEBRATION_WIDTH,
           celebrationColor);
}

// Adds the fading Keys to what is already drawn.
void Memory::drawPresses(ModeContext &context) {
  static_assert(PRESS_FADE_MS <= RIPPLE_MS + COMPLETED_PAUSE_MS,
                "Playback would cut the last press short");
  static_assert(PRESS_FADE_MS <= CELEBRATION_MS,
                "The score would cut the last press short");
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (!fading_[key]) continue;
    const uint32_t elapsed = context.now - pressedAt_[key];
    if (elapsed >= PRESS_FADE_MS) {
      fading_[key] = false;
      continue;
    }
    const float progress = static_cast<float>(elapsed) / PRESS_FADE_MS;
    const Color color = scaled(keyColor(key), fadeOutLevel(progress));
    context.frame.keys[key] = combined(context.frame.keys[key], color);
  }
}

void Memory::drawMistake(ModeContext &context) const {
  const uint32_t elapsed = context.now - phaseStartedAt_;
  if (elapsed < MISTAKE_FLASH_MS) {
    // Dark at its end, so that the correct Key stands out from it.
    const float progress = static_cast<float>(elapsed) / MISTAKE_FLASH_MS;
    const Color color = scaled(MISTAKE_COLOR, 1 - progress);
    for (Color &key : context.frame.keys) key = color;
  } else if ((elapsed - MISTAKE_FLASH_MS) % BLINK_MS < BLINK_MS / 2) {
    const uint8_t correct = sequence_[recalled_];
    context.frame.keys[correct] = keyColor(correct);
  }
}

void Memory::drawScore(ModeContext &context) const {
  static_assert(LONGEST_SEQUENCE <= 2 * KEY_COUNT,
                "The score would not fit on the Keys");
  if (score_ > KEY_COUNT) {
    const Color white = {BRIGHT_WHITE, BRIGHT_WHITE, BRIGHT_WHITE};
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      context.frame.keys[key] =
          key < score_ - KEY_COUNT ? white : keyColor(key);
    }
    return;
  }
  const uint32_t elapsed = context.now - phaseStartedAt_;
  const float progress = static_cast<float>(elapsed % PULSE_MS) / PULSE_MS;
  // From 0 to 1 and back.
  const float swell = (1 - cosf(progress * 2 * HALF_TURN)) / 2;
  const uint8_t level = lroundf(
      PULSE_MINIMUM_BRIGHTNESS +
      swell * (PULSE_MAXIMUM_BRIGHTNESS - PULSE_MINIMUM_BRIGHTNESS));
  const Color pulse = {level, level, level};
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    context.frame.keys[key] = key < score_ ? keyColor(key) : pulse;
  }
}
