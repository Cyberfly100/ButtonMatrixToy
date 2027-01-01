#include "Spot.h"

#include <math.h>

#include "ColorDistance.h"
#include "GreenRipple.h"
#include "Rainbow.h"
#include "RunEnd.h"

void Spot::start(ModeContext &context) { startRun(context); }

void Spot::startRun(ModeContext &context) {
  phase_ = Phase::OPENING_PAUSE;
  phaseStartedAt_ = context.now;
  found_ = 0;
  nearest_ = STARTING_NEAREST;
  farthest_ = STARTING_FARTHEST;
}

void Spot::update(ModeContext &context) {
  endTimedPhases(context);
  draw(context);
}

void Spot::keyPressed(uint8_t key, ModeContext &context) {
  endTimedPhases(context);
  if (phase_ == Phase::CHOICE) {
    choose(key, context);
  } else if (phase_ == Phase::WAITING) {
    startRun(context);
  }
  draw(context);
}

void Spot::choose(uint8_t key, ModeContext &context) {
  phaseStartedAt_ = context.now;
  if (key != targetKey_) {
    phase_ = Phase::MISTAKE;
    return;
  }
  found_++;
  phase_ = found_ == TARGETS ? Phase::CELEBRATION : Phase::RIPPLE;
}

void Spot::bringColorsCloser() {
  const float kept = (100 - CLOSER_PERCENT) / 100.0f;
  nearest_ = fmaxf(nearest_ * kept, MINIMUM_NEAREST);
  farthest_ = fmaxf(farthest_ * kept, MINIMUM_FARTHEST);
}

void Spot::endTimedPhases(ModeContext &context) {
  while (endPhaseIfOver(context)) {
  }
}

bool Spot::endPhaseIfOver(ModeContext &context) {
  // Without a default, so that the compiler warns about a missing phase.
  switch (phase_) {
    case Phase::OPENING_PAUSE:
      if (!moveOnAfter(OPENING_PAUSE_MS, Phase::TARGET, context.now)) {
        return false;
      }
      prepareTurn(context.random);
      return true;
    case Phase::TARGET:
      return moveOnAfter(TARGET_MS, Phase::DARK_GAP, context.now);
    case Phase::DARK_GAP:
      return moveOnAfter(DARK_GAP_MS, Phase::CHOICE, context.now);
    case Phase::RIPPLE:
      return moveOnAfter(GREEN_RIPPLE_MS, Phase::FOUND_PAUSE, context.now);
    case Phase::FOUND_PAUSE:
      if (!moveOnAfter(FOUND_PAUSE_MS, Phase::TARGET, context.now)) {
        return false;
      }
      bringColorsCloser();
      prepareTurn(context.random);
      return true;
    case Phase::CELEBRATION:
      return moveOnAfter(RunEnd::CELEBRATION_MS, Phase::WAITING, context.now);
    case Phase::MISTAKE:
      return moveOnAfter(RunEnd::MISTAKE_MS, Phase::WAITING, context.now);
    case Phase::CHOICE:
    case Phase::WAITING:
      return false;  // only end by a Key press
  }
  return false;
}

bool Spot::moveOnAfter(uint32_t duration, Phase next, uint32_t now) {
  if (now - phaseStartedAt_ < duration) return false;
  // Counted from when the phase was due to end, so that late updates do not
  // add up.
  phaseStartedAt_ += duration;
  phase_ = next;
  return true;
}

void Spot::prepareTurn(RandomSource &random) {
  chooseTarget(random);
  uint8_t wrong[KEY_COUNT - 1];
  chooseWrongColors(wrong, random);

  // Deals the colors out to the Keys, the Target last.
  uint8_t keys[KEY_COUNT];
  for (uint8_t i = 0; i < KEY_COUNT; i++) keys[i] = i;
  for (uint8_t left = KEY_COUNT; left > 1; left--) {
    const uint8_t drawn = random.below(left);
    choices_[keys[drawn]] = wrong[left - 2];
    keys[drawn] = keys[left - 1];
  }
  targetKey_ = keys[0];
  choices_[targetKey_] = target_;
}

// This and choosing the wrong colors go through all colors once and then draw
// from the fitting ones. That takes the same time whatever the random numbers
// are, while drawing until a color fits might take long.
void Spot::chooseTarget(RandomSource &random) {
  if (found_ == 0) {
    target_ = random.below(RAINBOW_COLORS);
    return;
  }
  const Oklab previous = oklab(rainbow(target_));
  uint8_t fitting[RAINBOW_COLORS];
  uint8_t count = 0;
  for (uint8_t position = 0; position < RAINBOW_COLORS; position++) {
    const float change = colorDistance(previous, oklab(rainbow(position)));
    if (change >= MINIMUM_TARGET_CHANGE) fitting[count++] = position;
  }
  target_ = fitting[random.below(count)];
}

void Spot::chooseWrongColors(uint8_t (&wrong)[KEY_COUNT - 1],
                             RandomSource &random) const {
  static_assert(2 * WRONG_KEYS_PER_SIDE < KEY_COUNT, "Too few wrong Keys");
  const Oklab target = oklab(rainbow(target_));
  // First the ones on one side of the Target, and then those on the other. A
  // color is on the side from which the way along the rainbow is shorter. As
  // the number of colors is odd, there is none just opposite the Target.
  uint8_t fitting[RAINBOW_COLORS - 1];
  uint8_t count = 0;
  uint8_t firstSide = 0;
  for (uint8_t steps = 1; steps < RAINBOW_COLORS; steps++) {
    const uint8_t position = (target_ + steps) % RAINBOW_COLORS;
    const float distance = colorDistance(target, oklab(rainbow(position)));
    if (distance < nearest_ || distance > farthest_) continue;
    fitting[count++] = position;
    if (steps <= RAINBOW_COLORS / 2) firstSide = count;
  }

  for (uint8_t i = 0; i < KEY_COUNT - 1; i++) {
    uint8_t drawn;
    if (i < WRONG_KEYS_PER_SIDE) {
      drawn = random.below(firstSide);
    } else if (i < 2 * WRONG_KEYS_PER_SIDE) {
      drawn = firstSide + random.below(count - firstSide);
    } else {
      drawn = random.below(count);
    }
    wrong[i] = fitting[drawn];
  }
}

void Spot::draw(ModeContext &context) const {
  static_assert(TARGETS <= RunEnd::HIGHEST_SCORE,
                "The score would not fit on the Keys");
  Frame &frame = context.frame;
  const uint32_t elapsed = context.now - phaseStartedAt_;
  frame.clear();
  switch (phase_) {
    case Phase::OPENING_PAUSE:
    case Phase::DARK_GAP:
    case Phase::FOUND_PAUSE:
      break;  // dark
    case Phase::TARGET:
      for (Color &key : frame.keys) key = rainbow(target_);
      break;
    case Phase::CHOICE:
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        frame.keys[key] = rainbow(choices_[key]);
      }
      break;
    case Phase::RIPPLE:
      drawGreenRipple(frame, elapsed, targetKey_);
      break;
    case Phase::CELEBRATION:
      RunEnd::drawCelebration(frame, elapsed, targetKey_);
      break;
    case Phase::MISTAKE:
      RunEnd::drawMistake(frame, elapsed, targetKey_, rainbow(target_));
      break;
    case Phase::WAITING:
      RunEnd::drawScore(frame, elapsed, found_);
      break;
  }
}
