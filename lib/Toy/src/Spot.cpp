#include "Spot.h"

#include <math.h>

#include "GreenRipple.h"
#include "Rainbow.h"
#include "RainbowLooks.h"
#include "RunEnd.h"
#include "Shuffle.h"

// How far along the rainbow to begin instead if the Target would be too similar
// to the previous one. Over a third of it on, the colors most likely differ
// enough. Has no common factor with RAINBOW_COLORS, to come to every start.
static const uint8_t NEXT_START = 97;

void Spot::start(ModeContext &context) { startRun(context); }

void Spot::startRun(ModeContext &context) {
  clock_.begin(Phase::OPENING_PAUSE, context.now);
  found_ = 0;
  distance_ = STARTING_DISTANCE;
}

void Spot::update(ModeContext &context) {
  endTimedPhases(context);
  draw(context);
}

void Spot::keyPressed(uint8_t key, ModeContext &context) {
  endTimedPhases(context);
  if (clock_.phase() == Phase::CHOICE) {
    choose(key, context);
  } else if (clock_.phase() == Phase::WAITING) {
    startRun(context);
  }
  draw(context);
}

void Spot::choose(uint8_t key, ModeContext &context) {
  if (key != targetKey_) {
    clock_.begin(Phase::MISTAKE, context.now);
    context.bestScore.report(found_, context.now, RunEnd::MISTAKE_MS);
    return;
  }
  found_++;
  if (found_ < TARGETS) {
    clock_.begin(Phase::RIPPLE, context.now);
    return;
  }
  clock_.begin(Phase::CELEBRATION, context.now);
  context.bestScore.report(found_, context.now, RunEnd::CELEBRATION_MS);
}

void Spot::bringColorsCloser() {
  const float kept = (100 - CLOSER_PERCENT) / 100.0f;
  distance_ = fmaxf(distance_ * kept, MINIMUM_DISTANCE);
}

void Spot::endTimedPhases(ModeContext &context) {
  while (endPhaseIfOver(context)) {
  }
}

bool Spot::endPhaseIfOver(ModeContext &context) {
  // Without a default, so that the compiler warns about a missing phase.
  switch (clock_.phase()) {
    case Phase::OPENING_PAUSE:
      if (!clock_.moveOnAfter(OPENING_PAUSE_MS, Phase::TARGET, context.now)) {
        return false;
      }
      prepareTurn(context.random);
      return true;
    case Phase::TARGET:
      return clock_.moveOnAfter(TARGET_MS, Phase::DARK_GAP, context.now);
    case Phase::DARK_GAP:
      return clock_.moveOnAfter(DARK_GAP_MS, Phase::CHOICE, context.now);
    case Phase::RIPPLE:
      return clock_.moveOnAfter(GREEN_RIPPLE_MS, Phase::FOUND_PAUSE,
                                context.now);
    case Phase::FOUND_PAUSE:
      if (!clock_.moveOnAfter(FOUND_PAUSE_MS, Phase::TARGET, context.now)) {
        return false;
      }
      bringColorsCloser();
      prepareTurn(context.random);
      return true;
    case Phase::CELEBRATION:
      return clock_.moveOnAfter(RunEnd::CELEBRATION_MS, Phase::WAITING,
                                context.now);
    case Phase::MISTAKE:
      return clock_.moveOnAfter(RunEnd::MISTAKE_MS, Phase::WAITING,
                                context.now);
    case Phase::CHOICE:
    case Phase::WAITING:
      return false;  // only end by a Key press
  }
  return false;
}

void Spot::prepareTurn(RandomSource &random) {
  uint8_t colors[KEY_COUNT];
  const uint8_t count = chooseColors(colors, random);
  target_ = colors[0];

  // Every color shows on one Key. Any Keys left over go to the last half of the
  // colors in turn, so that the Target is not the only one that shows once.
  shuffle(colors + 1, count - 1, random);
  const uint8_t single = (count + 1) / 2;
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    choices_[i] =
        colors[i < count ? i : single + (i - count) % (count - single)];
  }
  shuffle(choices_, KEY_COUNT, random);
  targetKey_ = 0;
  while (choices_[targetKey_] != target_) targetKey_++;
}

uint8_t Spot::chooseColors(uint8_t (&colors)[KEY_COUNT], RandomSource &random) {
  const RainbowLooks looks;
  // Where the Target lies among the colors, as a fraction of 65536. If that
  // color is too close to the previous Target, others are tried, but for the
  // same place. Drawing from the remaining colors instead would favor the outer
  // ones, and now and then there are none. At most five choices of colors are
  // needed with the distances in Spot.h.
  const uint32_t place = random.below(65536);
  uint8_t start = random.below(RAINBOW_COLORS);
  uint8_t count = 0;
  uint8_t drawn = 0;
  for (uint8_t i = 0; i < RAINBOW_COLORS; i++) {
    count = looks.takeFrom(start, distance_, colors, KEY_COUNT);
    drawn = place * count / 65536;
    if (found_ == 0) break;
    if (looks.distance(target_, colors[drawn]) >= MINIMUM_CLEAR_CHANGE) break;
    start = (start + NEXT_START) % RAINBOW_COLORS;
  }
  const uint8_t target = colors[drawn];
  colors[drawn] = colors[0];
  colors[0] = target;
  return count;
}

void Spot::draw(ModeContext &context) const {
  static_assert(TARGETS <= RunEnd::HIGHEST_SCORE,
                "The score would not fit on the Keys");
  Frame &frame = context.frame;
  const uint32_t elapsed = clock_.elapsed(context.now);
  frame.clear();
  switch (clock_.phase()) {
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
      RunEnd::drawScoreScreen(context, elapsed, found_);
      break;
  }
}
