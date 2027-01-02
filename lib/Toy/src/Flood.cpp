#include "Flood.h"

#include "Brightness.h"
#include "GreenRipple.h"
#include "Hint.h"
#include "RainbowLooks.h"
#include "RainbowRipple.h"
#include "RunEnd.h"

// Needed in C++11, as it is not only used at compile time.
constexpr Flood::Difficulty Flood::DIFFICULTIES[];

static const uint8_t CORNERS_OF_GRID[] = {
    0, KEYS_PER_SIDE - 1, KEY_COUNT - KEYS_PER_SIDE, KEY_COUNT - 1};

void Flood::start(ModeContext &context) {
  clock_.begin(Phase::PLAYING, context.now);
  solved_ = 0;
  showNewPuzzle(context.now, context.random);
  draw(context);
}

void Flood::showNewPuzzle(uint32_t appearedAt, RandomSource &random) {
  choosePuzzle(random);
  chooseColors(random);
  area_ = puzzle_.startingArea(corner_);
  areaColor_ = puzzle_.colorOf(corner_);
  breathingSince_ = appearedAt;
  presses_ = 0;
  hadHint_ = false;
}

const Flood::Difficulty &Flood::difficulty() const {
  const uint8_t last = sizeof(DIFFICULTIES) / sizeof(Difficulty) - 1;
  const uint8_t index = solved_ / PUZZLES_PER_DIFFICULTY;
  return DIFFICULTIES[index < last ? index : last];
}

void Flood::choosePuzzle(RandomSource &random) {
  const Difficulty &wanted = difficulty();
  length_ = wanted.minimumLength +
            random.below(wanted.maximumLength - wanted.minimumLength + 1);
  corner_ = CORNERS_OF_GRID[random.below(4)];
  do {
    puzzle_.fill(wanted.colors, random);
  } while (!puzzle_.hasEveryColor() ||
           solver_.fewestPresses(puzzle_, puzzle_.startingArea(corner_),
                                 length_) != length_);
}

void Flood::chooseColors(RandomSource &random) {
  // Not one of the latest colors, as those could come out the same again.
  uint8_t start;
  bool isLatest;
  do {
    start = random.below(RAINBOW_COLORS);
    isLatest = false;
    for (uint8_t position : positions_) isLatest |= position == start;
  } while (isLatest);
  const RainbowLooks looks;
  looks.takeFarthestFrom(start, positions_, puzzle_.colors());
}

void Flood::update(ModeContext &context) {
  endTimedPhases(context);
  draw(context);
}

void Flood::keyPressed(uint8_t key, ModeContext &context) {
  endTimedPhases(context);
  press(key, context.now);
  draw(context);
}

void Flood::endTimedPhases(ModeContext &context) {
  while (endPhaseIfOver(context)) {
  }
}

bool Flood::endPhaseIfOver(ModeContext &context) {
  // Without a default, so that the compiler warns about a missing phase.
  switch (clock_.phase()) {
    case Phase::PLAYING:
      if (!clock_.moveOnAfter(HINT_AFTER_MS, Phase::HINT, context.now)) {
        return false;
      }
      showHint();
      return true;
    case Phase::HINT:
      return false;  // only ends by a Key press
    case Phase::SOLVED:
      return clock_.moveOnAfter(
          SOLVED_MS,
          presses_ == length_ && !hadHint_ ? Phase::RAINBOW_RIPPLE
                                           : Phase::GREEN_RIPPLE,
          context.now);
    case Phase::RAINBOW_RIPPLE:
      return clock_.moveOnAfter(RAINBOW_RIPPLE_MS, Phase::SOLVED_PAUSE,
                                context.now);
    case Phase::GREEN_RIPPLE:
      return clock_.moveOnAfter(GREEN_RIPPLE_MS, Phase::SOLVED_PAUSE,
                                context.now);
    case Phase::SOLVED_PAUSE:
      if (!clock_.moveOnAfter(SOLVED_PAUSE_MS, Phase::PLAYING, context.now)) {
        return false;
      }
      if (solved_ < UINT8_MAX) solved_++;
      // From when it was due, so that a late update does not delay its breath.
      showNewPuzzle(context.now - clock_.elapsed(context.now), context.random);
      return true;
  }
  return false;
}

void Flood::showHint() {
  uint8_t fewest = KEY_COUNT;  // more than any Puzzle takes
  for (uint8_t color = 0; color < puzzle_.colors(); color++) {
    const KeySet touching = puzzle_.touching(area_, color);
    if (touching == 0) continue;
    // Gives up at as many presses as the best color so far needs.
    const uint8_t presses = solver_.fewestPresses(
        puzzle_, puzzle_.grown(area_, color), fewest - 1);
    if (presses >= fewest) continue;
    hinted_ = firstOf(touching);
    fewest = presses;
  }
  hadHint_ = true;
}

void Flood::press(uint8_t key, uint32_t now) {
  // From when the Puzzle is solved until the next one appears.
  if (area_ == WHOLE_GRID) return;
  clock_.begin(Phase::PLAYING, now);  // even if the press has no effect
  // A Key in the Area shows its color, not the one it had at first.
  if (area_ & keyBit(key)) return;
  const uint8_t color = puzzle_.colorOf(key);
  const KeySet grown = puzzle_.grown(area_, color);
  if (grown == area_) return;
  area_ = grown;
  areaColor_ = color;
  breathingSince_ = now;  // so that the new color shows at full strength first
  presses_++;
  lastPressed_ = key;
  if (area_ == WHOLE_GRID) clock_.begin(Phase::SOLVED, now);
}

void Flood::draw(ModeContext &context) {
  Frame &frame = context.frame;
  const uint32_t elapsed = clock_.elapsed(context.now);
  frame.clear();
  switch (clock_.phase()) {
    case Phase::PLAYING:
    case Phase::HINT:
      drawGrid(frame, breath(context.now - breathingSince_, BREATH_MS,
                             BREATH_MINIMUM));
      // In the white of flashes, to outshine the colors of the other Keys.
      if (clock_.phase() == Phase::HINT) {
        drawHint(frame, elapsed, hinted_, RunEnd::WHITE);
      }
      break;
    case Phase::SOLVED:
      drawGrid(frame, 1);
      break;
    case Phase::RAINBOW_RIPPLE:
      drawRainbowRipple(frame, elapsed, lastPressed_);
      break;
    case Phase::GREEN_RIPPLE:
      drawGreenRipple(frame, elapsed, lastPressed_);
      break;
    case Phase::SOLVED_PAUSE:
      break;  // dark
  }
}

void Flood::drawGrid(Frame &frame, float areaLevel) const {
  const Color areaColor = scaled(rainbow(positions_[areaColor_]), areaLevel);
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    frame.keys[key] = area_ & keyBit(key)
                          ? areaColor
                          : rainbow(positions_[puzzle_.colorOf(key)]);
  }
}
