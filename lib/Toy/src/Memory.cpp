#include "Memory.h"

#include <math.h>

#include "Brightness.h"
#include "Rainbow.h"

static const Color MISTAKE_COLOR = {Memory::MISTAKE_FLASH_BRIGHTNESS, 0, 0};

static const float HALF_TURN = 3.14159265f;  // in radians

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
  phase_ = Phase::COMPLETED_PAUSE;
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
      return length_ * stepMs_;
    case Phase::COMPLETED_PAUSE:
      return COMPLETED_PAUSE_MS;
    case Phase::MISTAKE:
      return MISTAKE_FLASH_MS + BLINKS * BLINK_MS;
    default:
      return 0;  // not timed
  }
}

void Memory::endTimedPhases(ModeContext &context) {
  while (!isUntimed()) {
    const uint32_t duration = phaseDuration();
    if (context.now - phaseStartedAt_ < duration) return;
    // Counted from when the phase was due to end, so that late updates do not
    // add up.
    phaseStartedAt_ += duration;
    if (phase_ == Phase::PLAYBACK) {
      phase_ = Phase::RECALL;
      recalled_ = 0;
    } else if (phase_ == Phase::MISTAKE || score_ == LONGEST_SEQUENCE) {
      phase_ = Phase::WAITING;
    } else {
      if (phase_ == Phase::COMPLETED_PAUSE) {
        addKey(context.random);
        speedUp();
      }
      phase_ = Phase::PLAYBACK;
    }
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
    drawPresses(context);
  }
}

void Memory::drawPlayback(ModeContext &context) const {
  const uint32_t elapsed = context.now - phaseStartedAt_;
  const float litMs = stepMs_ * LIT_PERCENT / 100.0f;
  const float progress = (elapsed % stepMs_) / litMs;
  if (progress >= 1) return;
  const uint8_t key = sequence_[elapsed / stepMs_];
  context.frame.keys[key] = scaled(keyColor(key), sinf(progress * HALF_TURN));
}

void Memory::drawPresses(ModeContext &context) {
  static_assert(PRESS_FADE_MS <= COMPLETED_PAUSE_MS,
                "Playback would cut the last press short");
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (!fading_[key]) continue;
    const uint32_t elapsed = context.now - pressedAt_[key];
    if (elapsed >= PRESS_FADE_MS) {
      fading_[key] = false;
      continue;
    }
    const float progress = static_cast<float>(elapsed) / PRESS_FADE_MS;
    context.frame.keys[key] = scaled(keyColor(key), fadeOutLevel(progress));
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
