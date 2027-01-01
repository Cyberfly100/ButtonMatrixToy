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
  clock_.begin(Phase::FIRST_KEY, context.now);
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
  if (clock_.phase() == Phase::WAITING) {
    startRun(context);
  } else if (panel_.isInPlay(key)) {  // none is during the ripple
    choose(key, context);
  }
  draw(context);
}

void Memory::endTimedPhase(ModeContext &context) {
  if (clock_.phase() == Phase::MISMATCH) {
    clock_.moveOnAfter(MISMATCH_MS, Phase::FIRST_KEY, context.now);
  } else if (clock_.phase() == Phase::RIPPLE) {
    clock_.moveOnAfter(RAINBOW_RIPPLE_MS, Phase::WAITING, context.now);
  }
}

void Memory::choose(uint8_t key, ModeContext &context) {
  if (clock_.phase() == Phase::SECOND_KEY) {
    if (key != first_) chooseSecond(key, context);
    return;
  }
  // Also cuts a Mismatch short, which hides both of its Keys.
  first_ = key;
  clock_.begin(Phase::SECOND_KEY, context.now);
}

void Memory::chooseSecond(uint8_t key, ModeContext &context) {
  if (panel_.arePartners(first_, key)) {
    match(key, context);
    return;
  }
  if (isAvoidable(key) && score_ > 0) score_--;
  seen_[first_] = seen_[key] = true;
  second_ = key;
  clock_.begin(Phase::MISMATCH, context.now);
}

bool Memory::isAvoidable(uint8_t second) const {
  if (seen_[second]) return true;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (seen_[key] && panel_.arePartners(key, first_)) return true;
  }
  return false;
}

void Memory::match(uint8_t key, ModeContext &context) {
  for (uint8_t matched : {first_, key}) {
    panel_.takeOut(matched);
    matches_.press(matched, context.now, panel_.colorOf(matched));
  }
  if (!panel_.isEmpty()) {
    clock_.begin(Phase::FIRST_KEY, context.now);
    return;
  }
  clock_.begin(Phase::RIPPLE, context.now);
  context.bestScore.report(score_, context.now, RAINBOW_RIPPLE_MS);
  emptiedBy_ = key;
}

void Memory::draw(ModeContext &context) {
  static_assert(STARTING_SCORE <= RunEnd::HIGHEST_SCORE,
                "The score would not fit on the Keys");
  static_assert(MATCH_FADE_MS <= RAINBOW_RIPPLE_MS,
                "The score would cut the last match short");
  const uint32_t elapsed = clock_.elapsed(context.now);
  if (clock_.phase() == Phase::WAITING) {
    RunEnd::drawScoreScreen(context, elapsed, score_);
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
  if (clock_.phase() == Phase::RIPPLE) {
    drawRainbowRipple(context.frame, elapsed, emptiedBy_);
  }
}

bool Memory::isShowing(uint8_t key) const {
  if (clock_.phase() == Phase::SECOND_KEY) return key == first_;
  return clock_.phase() == Phase::MISMATCH && (key == first_ || key == second_);
}
