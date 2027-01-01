#include "Memory.h"

#include <initializer_list>

#include "RainbowRipple.h"
#include "RunEnd.h"

static const Color HIDDEN_COLOR = {Memory::HIDDEN_BRIGHTNESS,
                                   Memory::HIDDEN_BRIGHTNESS,
                                   Memory::HIDDEN_BRIGHTNESS};

void Memory::start(ModeContext &context) {
  startRun(context);
  draw(context);
}

void Memory::startRun(ModeContext &context) {
  phase_ = Phase::FIRST_KEY;
  panel_.fill(COLOR_DISTANCE, context.random);
  matches_.clear();
  for (bool &seen : seen_) seen = false;
  score_ = STARTING_SCORE;
}

void Memory::update(ModeContext &context) {
  endTimedPhase(context);
  draw(context);
}

void Memory::keyPressed(uint8_t key, ModeContext &context) {
  endTimedPhase(context);
  if (phase_ == Phase::WAITING) {
    startRun(context);
  } else if (panel_.isInPlay(key)) {  // none is during the ripple
    choose(key, context.now);
  }
  draw(context);
}

void Memory::endTimedPhase(ModeContext &context) {
  const uint32_t elapsed = context.now - phaseStartedAt_;
  if (phase_ == Phase::MISMATCH && elapsed >= MISMATCH_MS) {
    phase_ = Phase::FIRST_KEY;
  } else if (phase_ == Phase::RIPPLE && elapsed >= RAINBOW_RIPPLE_MS) {
    phase_ = Phase::WAITING;
    // Counted from when the ripple was due to end, not from a late update.
    phaseStartedAt_ += RAINBOW_RIPPLE_MS;
  }
}

void Memory::choose(uint8_t key, uint32_t now) {
  if (phase_ == Phase::SECOND_KEY) {
    if (key != first_) chooseSecond(key, now);
    return;
  }
  // Also cuts a Mismatch short, which hides both of its Keys.
  first_ = key;
  phase_ = Phase::SECOND_KEY;
}

void Memory::chooseSecond(uint8_t key, uint32_t now) {
  if (panel_.arePartners(first_, key)) {
    match(key, now);
    return;
  }
  if (isAvoidable(key) && score_ > 0) score_--;
  seen_[first_] = seen_[key] = true;
  second_ = key;
  phase_ = Phase::MISMATCH;
  phaseStartedAt_ = now;
}

bool Memory::isAvoidable(uint8_t second) const {
  if (seen_[second]) return true;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (seen_[key] && panel_.arePartners(key, first_)) return true;
  }
  return false;
}

void Memory::match(uint8_t key, uint32_t now) {
  for (uint8_t matched : {first_, key}) {
    panel_.takeOut(matched);
    matches_.press(matched, now, panel_.colorOf(matched));
  }
  if (!panel_.isEmpty()) {
    phase_ = Phase::FIRST_KEY;
    return;
  }
  phase_ = Phase::RIPPLE;
  phaseStartedAt_ = now;
  emptiedBy_ = key;
}

void Memory::draw(ModeContext &context) {
  static_assert(STARTING_SCORE <= RunEnd::HIGHEST_SCORE,
                "The score would not fit on the Keys");
  static_assert(MATCH_FADE_MS <= RAINBOW_RIPPLE_MS,
                "The score would cut the last match short");
  const uint32_t elapsed = context.now - phaseStartedAt_;
  if (phase_ == Phase::WAITING) {
    RunEnd::drawScore(context.frame, elapsed, score_);
    return;
  }
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    Color &color = context.frame.keys[key];
    if (!panel_.isInPlay(key)) {
      color = matches_.colorOf(key, context.now);
    } else {
      color = isShowing(key) ? panel_.colorOf(key) : HIDDEN_COLOR;
    }
  }
  // Over the last two Keys, which still fade.
  if (phase_ == Phase::RIPPLE) {
    drawRainbowRipple(context.frame, elapsed, emptiedBy_);
  }
}

bool Memory::isShowing(uint8_t key) const {
  if (phase_ == Phase::SECOND_KEY) return key == first_;
  return phase_ == Phase::MISMATCH && (key == first_ || key == second_);
}
