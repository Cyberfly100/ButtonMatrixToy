#include "LightsOut.h"

#include "ColorDistance.h"
#include "GreenRipple.h"
#include "Neighbor.h"
#include "Rainbow.h"
#include "RainbowRipple.h"

// The Keys that a press flips.
static KeySet flippedBy(uint8_t key) {
  KeySet flipped = keyBit(key);
  for (uint8_t direction = 0; direction < DIRECTIONS; direction++) {
    const uint8_t next = neighbor(key, direction);
    if (next != OUTSIDE) flipped |= keyBit(next);
  }
  return flipped;
}

// The order of presses does not matter, and a second press of a Key undoes the
// first. So a solution of a grid is a set of Keys. Pressing all Keys of one of
// these sets changes nothing, and no other sets do that. They are found by
// choosing any Keys of the top row, and then in each row those that turn the
// row above dark again.
static const KeySet NEUTRAL_SETS[] = {
    0x0000, 0x135E, 0x278B, 0x34D5, 0x4E1D, 0x5D43, 0x6996, 0x7AC8,
    0x8CA7, 0x9FF9, 0xAB2C, 0xB872, 0xC2BA, 0xD1E4, 0xE531, 0xF66F,
};

// A solution with the fewest presses of the grid that the given one solves. All
// its solutions are the given one combined with each of the neutral sets.
static KeySet shortestSolution(KeySet solution) {
  KeySet shortest = solution;
  uint8_t fewest = countOf(solution);
  for (KeySet neutral : NEUTRAL_SETS) {
    const KeySet other = solution ^ neutral;
    const uint8_t count = countOf(other);
    if (count >= fewest) continue;
    shortest = other;
    fewest = count;
  }
  return shortest;
}

// The grid that pressing these Keys turns dark.
static KeySet gridSolvedBy(KeySet solution) {
  KeySet grid = 0;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (solution & keyBit(key)) grid ^= flippedBy(key);
  }
  return grid;
}

// A Shortest Solution of this length, for a grid other than the previous one.
// Every grid has equally many solutions, so a random set of Keys solves each
// with the same chance. Drawing sets of the right length instead would favor
// grids with several Shortest Solutions. For the rarest length, only one draw
// in 273 fits, which takes the board one or two milliseconds to find.
static KeySet drawSolution(uint8_t length, KeySet previousGrid,
                           RandomSource &random) {
  while (true) {
    const KeySet solution = shortestSolution(random.below(1UL << KEY_COUNT));
    if (countOf(solution) == length && gridSolvedBy(solution) != previousGrid) {
      return solution;
    }
  }
}

// A random position on the rainbow that is clearly different from another. For
// any color, that is true of at least 4 in 9 others.
static uint8_t drawColor(uint8_t previous, RandomSource &random) {
  const ColorLook previousLook = lookOf(rainbow(previous));
  while (true) {
    const uint8_t color = random.below(RAINBOW_COLORS);
    const ColorLook look = lookOf(rainbow(color));
    if (colorDistance(previousLook, look) >= MINIMUM_CLEAR_CHANGE) return color;
  }
}

void LightsOut::start(ModeContext &context) {
  clock_.begin(Phase::PLAYING, context.now);
  solved_ = 0;
  puzzle_ = 0;
  fades_.clear();
  showNewPuzzle(context.random);
  draw(context);
}

void LightsOut::showNewPuzzle(RandomSource &random) {
  const bool isFirst = puzzle_ == 0;
  color_ = isFirst ? random.below(RAINBOW_COLORS) : drawColor(color_, random);
  length_ = chooseLength(random);
  solution_ = drawSolution(length_, puzzle_, random);
  puzzle_ = gridSolvedBy(solution_);
  lit_ = puzzle_;
  presses_ = 0;
  hadHint_ = false;
}

uint8_t LightsOut::chooseLength(RandomSource &random) const {
  const uint8_t length = 1 + solved_ / PUZZLES_PER_LENGTH;
  if (length <= MAXIMUM_LENGTH) return length;
  return MIXED_MINIMUM_LENGTH +
         random.below(MAXIMUM_LENGTH - MIXED_MINIMUM_LENGTH + 1);
}

void LightsOut::update(ModeContext &context) {
  endTimedPhases(context);
  draw(context);
}

void LightsOut::keyPressed(uint8_t key, ModeContext &context) {
  endTimedPhases(context);
  // Nothing is lit from when the Puzzle is solved until the next one appears.
  if (lit_ != 0) press(key, context.now);
  draw(context);
}

void LightsOut::endTimedPhases(ModeContext &context) {
  while (endPhaseIfOver(context)) {
  }
}

bool LightsOut::endPhaseIfOver(ModeContext &context) {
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
      showNewPuzzle(context.random);
      return true;
  }
  return false;
}

void LightsOut::showHint() {
  const KeySet shortest = shortestSolution(solution_);
  hinted_ = 0;
  while (!(shortest & keyBit(hinted_))) hinted_++;
  hadHint_ = true;
}

void LightsOut::press(uint8_t key, uint32_t now) {
  flip(key, now);
  solution_ ^= keyBit(key);
  presses_++;
  lastPressed_ = key;
  if (lit_ != 0) {
    clock_.begin(Phase::PLAYING, now);
  } else {
    if (solved_ < MAXIMUM_LENGTH * PUZZLES_PER_LENGTH) solved_++;
    const bool isBest = presses_ == length_ && !hadHint_;
    clock_.begin(isBest ? Phase::RAINBOW_RIPPLE : Phase::GREEN_RIPPLE, now);
  }
}

void LightsOut::flip(uint8_t key, uint32_t now) {
  const KeySet flipped = flippedBy(key);
  const Color color = rainbow(color_);
  for (uint8_t other = 0; other < KEY_COUNT; other++) {
    if (lit_ & flipped & keyBit(other)) fades_.press(other, now, color);
  }
  lit_ ^= flipped;
}

void LightsOut::draw(ModeContext &context) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    context.frame.keys[key] =
        lit_ & keyBit(key) ? rainbow(color_) : fades_.colorOf(key, context.now);
  }
  const uint32_t elapsed = clock_.elapsed(context.now);
  if (clock_.phase() == Phase::HINT) {
    const Color white = {HINT_WHITE, HINT_WHITE, HINT_WHITE};
    Color &hinted = context.frame.keys[hinted_];
    hinted = mixed(white, hinted, breath(elapsed, HINT_BREATH_MS, 0));
  } else if (clock_.phase() == Phase::RAINBOW_RIPPLE) {
    drawRainbowRipple(context.frame, elapsed, lastPressed_);
  } else if (clock_.phase() == Phase::GREEN_RIPPLE) {
    drawGreenRipple(context.frame, elapsed, lastPressed_);
  }
}
