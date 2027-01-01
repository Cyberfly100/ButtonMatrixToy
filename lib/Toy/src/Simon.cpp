#include "Simon.h"

#include <math.h>

#include "Brightness.h"
#include "GreenRipple.h"
#include "Rainbow.h"
#include "RunEnd.h"
#include "Speed.h"

// Both colors at once, without getting brighter than the brighter one.
static Color combined(const Color &a, const Color &b) {
  return {a.r > b.r ? a.r : b.r, a.g > b.g ? a.g : b.g, a.b > b.b ? a.b : b.b};
}

void Simon::start(ModeContext &context) { startRun(context); }

void Simon::startRun(ModeContext &context) {
  clock_.begin(Phase::OPENING_PAUSE, context.now);
  length_ = 0;
  addKey(context.random);
  stepMs_ = STARTING_STEP_MS;
  score_ = 0;
  presses_.clear();
}

void Simon::update(ModeContext &context) {
  endTimedPhases(context);
  draw(context);
}

void Simon::keyPressed(uint8_t key, ModeContext &context) {
  endTimedPhases(context);
  if (clock_.phase() == Phase::RECALL) {
    recall(key, context);
  } else if (clock_.phase() == Phase::WAITING) {
    startRun(context);
  }
  draw(context);
}

void Simon::recall(uint8_t key, ModeContext &context) {
  if (key != sequence_[recalled_]) {
    clock_.begin(Phase::MISTAKE, context.now);
    context.bestScore.report(score_, context.now, RunEnd::MISTAKE_MS);
    return;
  }
  presses_.press(key, context.now);
  recalled_++;
  if (recalled_ < length_) return;
  score_ = length_;
  if (length_ < LONGEST_SEQUENCE) {
    clock_.begin(Phase::RIPPLE, context.now);
    return;
  }
  clock_.begin(Phase::CELEBRATION, context.now);
  context.bestScore.report(score_, context.now, RunEnd::CELEBRATION_MS);
}

uint32_t Simon::litMs() const { return stepMs_ * LIT_PERCENT / 100; }

void Simon::endTimedPhases(ModeContext &context) {
  while (endPhaseIfOver(context)) {
  }
}

bool Simon::endPhaseIfOver(ModeContext &context) {
  // Without a default, so that the compiler warns about a missing phase.
  switch (clock_.phase()) {
    case Phase::OPENING_PAUSE:
      return clock_.moveOnAfter(OPENING_PAUSE_MS, Phase::PLAYBACK, context.now);
    case Phase::PLAYBACK: {
      const uint32_t duration = (length_ - 1) * stepMs_ + litMs();
      if (!clock_.moveOnAfter(duration, Phase::RECALL, context.now)) {
        return false;
      }
      recalled_ = 0;
      return true;
    }
    case Phase::RIPPLE:
      return clock_.moveOnAfter(GREEN_RIPPLE_MS, Phase::COMPLETED_PAUSE,
                                context.now);
    case Phase::COMPLETED_PAUSE:
      if (!clock_.moveOnAfter(COMPLETED_PAUSE_MS, Phase::PLAYBACK,
                              context.now)) {
        return false;
      }
      addKey(context.random);
      speedUp();
      return true;
    case Phase::CELEBRATION:
      return clock_.moveOnAfter(RunEnd::CELEBRATION_MS, Phase::WAITING,
                                context.now);
    case Phase::MISTAKE:
      return clock_.moveOnAfter(RunEnd::MISTAKE_MS, Phase::WAITING,
                                context.now);
    case Phase::RECALL:
    case Phase::WAITING:
      return false;  // only end by a Key press
  }
  return false;
}

// Adds a random Key, but never the same one three times in a row.
void Simon::addKey(RandomSource &random) {
  const bool repeated =
      length_ >= 2 && sequence_[length_ - 1] == sequence_[length_ - 2];
  uint8_t key = random.below(repeated ? KEY_COUNT - 1 : KEY_COUNT);
  // Skips the repeated Key, so that all others stay equally likely.
  if (repeated && key >= sequence_[length_ - 1]) key++;
  sequence_[length_] = key;
  length_++;
}

void Simon::speedUp() {
  stepMs_ = shortenedStep(stepMs_, SPEED_UP_PERCENT, MINIMUM_STEP_MS);
}

void Simon::draw(ModeContext &context) {
  static_assert(LONGEST_SEQUENCE <= RunEnd::HIGHEST_SCORE,
                "The score would not fit on the Keys");
  Frame &frame = context.frame;
  const uint32_t elapsed = clock_.elapsed(context.now);
  frame.clear();
  if (clock_.phase() == Phase::PLAYBACK) {
    drawPlayback(context);
  } else if (clock_.phase() == Phase::MISTAKE) {
    const uint8_t correct = sequence_[recalled_];
    RunEnd::drawMistake(frame, elapsed, correct, keyColor(correct));
  } else if (clock_.phase() == Phase::WAITING) {
    RunEnd::drawScoreScreen(context, elapsed, score_);
  } else {
    const uint8_t last = sequence_[length_ - 1];
    if (clock_.phase() == Phase::RIPPLE) drawGreenRipple(frame, elapsed, last);
    if (clock_.phase() == Phase::CELEBRATION) {
      RunEnd::drawCelebration(frame, elapsed, last);
    }
    drawPresses(context);
  }
}

void Simon::drawPlayback(ModeContext &context) const {
  const uint32_t elapsed = clock_.elapsed(context.now);
  const uint32_t stepElapsed = elapsed % stepMs_;
  if (stepElapsed >= litMs()) return;
  const float progress = static_cast<float>(stepElapsed) / litMs();
  const uint8_t key = sequence_[elapsed / stepMs_];
  context.frame.keys[key] = scaled(keyColor(key), sinf(progress * HALF_TURN));
}

// Adds the fading Keys to what is already drawn.
void Simon::drawPresses(ModeContext &context) {
  static_assert(PRESS_FADE_MS <= GREEN_RIPPLE_MS + COMPLETED_PAUSE_MS,
                "Playback would cut the last press short");
  static_assert(PRESS_FADE_MS <= RunEnd::CELEBRATION_MS,
                "The score would cut the last press short");
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    Color &color = context.frame.keys[key];
    color = combined(color, presses_.colorOf(key, context.now));
  }
}
