#include "Pairs.h"

#include <math.h>

#include <initializer_list>

#include "Brightness.h"
#include "RainbowRipple.h"

static const Color MISMATCH_COLOR = {Pairs::MISMATCH_FLASH_BRIGHTNESS,
                                     Pairs::MISMATCH_FLASH_BRIGHTNESS,
                                     Pairs::MISMATCH_FLASH_BRIGHTNESS};

void Pairs::start(ModeContext &context) {
  distance_ = STARTING_DISTANCE;
  clock_.begin(Phase::PLAYING, context.now);
  matches_.clear();
  showNewPanel(context.random);
  draw(context);
}

void Pairs::showNewPanel(RandomSource &random) {
  panel_.fill(distance_, random);
  selected_ = NO_KEY;
  for (bool &flashing : flashing_) flashing = false;
}

void Pairs::update(ModeContext &context) {
  endTimedPhases(context);
  draw(context);
}

void Pairs::keyPressed(uint8_t key, ModeContext &context) {
  endTimedPhases(context);
  // No Key is in play from when the Panel is empty until the next one appears.
  if (panel_.isInPlay(key)) choose(key, context.now);
  draw(context);
}

void Pairs::endTimedPhases(ModeContext &context) {
  if (clock_.phase() == Phase::RIPPLE) {
    clock_.moveOnAfter(RAINBOW_RIPPLE_MS, Phase::EMPTIED_PAUSE, context.now);
  }
  if (clock_.phase() == Phase::EMPTIED_PAUSE &&
      clock_.moveOnAfter(EMPTIED_PAUSE_MS, Phase::PLAYING, context.now)) {
    bringColorsCloser();
    showNewPanel(context.random);
  }
}

void Pairs::bringColorsCloser() {
  const float kept = (100 - CLOSER_PERCENT) / 100.0f;
  distance_ = fmaxf(distance_ * kept, MINIMUM_DISTANCE);
}

void Pairs::choose(uint8_t key, uint32_t now) {
  if (selected_ == NO_KEY) {
    select(key, now);
  } else if (key == selected_) {
    selected_ = NO_KEY;
  } else if (panel_.arePartners(key, selected_)) {
    match(key, now);
  } else {
    flashing_[key] = true;
    flashedAt_[key] = now;
  }
}

void Pairs::select(uint8_t key, uint32_t now) {
  selected_ = key;
  selectedAt_ = now;
  flashing_[key] = false;  // so that the player sees it breathe
}

void Pairs::match(uint8_t key, uint32_t now) {
  for (uint8_t matched : {selected_, key}) {
    panel_.takeOut(matched);
    matches_.press(matched, now, panel_.colorOf(matched));
  }
  selected_ = NO_KEY;
  if (!panel_.isEmpty()) return;
  clock_.begin(Phase::RIPPLE, now);
  emptiedBy_ = key;
}

void Pairs::draw(ModeContext &context) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    context.frame.keys[key] = panel_.isInPlay(key)
                                  ? shownColor(key, context.now)
                                  : matches_.colorOf(key, context.now);
  }
  if (clock_.phase() == Phase::RIPPLE) {
    // Over the last two Keys, which still fade.
    drawRainbowRipple(context.frame, clock_.elapsed(context.now), emptiedBy_);
  }
}

Color Pairs::shownColor(uint8_t key, uint32_t now) {
  if (flashing_[key]) {
    if (now - flashedAt_[key] < MISMATCH_FLASH_MS) return MISMATCH_COLOR;
    flashing_[key] = false;
  }
  const Color color = panel_.colorOf(key);
  if (key != selected_) return color;
  const float progress =
      static_cast<float>((now - selectedAt_) % BREATH_MS) / BREATH_MS;
  // From 1 to 0 and back.
  const float swell = (1 + cosf(progress * 2 * HALF_TURN)) / 2;
  return scaled(color, BREATH_MINIMUM + swell * (1 - BREATH_MINIMUM));
}
