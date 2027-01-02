#pragma once

#include "FloodPuzzle.h"
#include "Mode.h"
#include "PhaseClock.h"

// The player brings the grid of one Puzzle after another to a single color, by
// growing the Area.
class Flood : public Mode {
 public:
  // What a Puzzle is like: its number of colors, and the length of its Shortest
  // Solution, where each from the minimum to the maximum is equally likely.
  struct Difficulty {
    uint8_t colors;
    uint8_t minimumLength;
    uint8_t maximumLength;
  };
  // Each goes for this many Puzzles, and the last one for all after them. Check
  // how rare a length is before using it, as Puzzles are drawn until one fits.
  static const uint8_t PUZZLES_PER_DIFFICULTY = 2;
  static constexpr Difficulty DIFFICULTIES[] = {
      {3, 3, 3}, {3, 4, 4}, {4, 5, 5}, {5, 6, 6}, {6, 7, 7}, {6, 7, 8},
  };

  static const uint32_t BREATH_MS = 1500;  // of the Area
  // Of the color's full brightness. Deep enough to stand out, as the eye hardly
  // notices a drop to a third.
  static constexpr float BREATH_MINIMUM = 0.1f;

  // How long a new color takes from the corner of the Area to the opposite one.
  static const uint32_t SPREAD_MS = 250;

  // How long the pressed Key is dark after a press without effect.
  static const uint32_t NO_EFFECT_MS = 150;

  // How long a solved grid stands still before the ripple, once the last color
  // has spread.
  static const uint32_t SOLVED_MS = 300;
  // Between the ripple and the next Puzzle or the Second Try.
  static const uint32_t SOLVED_PAUSE_MS = 500;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  enum class Phase : uint8_t {
    PLAYING,  // since the last press or since the Puzzle appeared
    HINT,     // until a press
    SOLVED,   // the last color spreads, and then the grid stands still
    RAINBOW_RIPPLE,
    GREEN_RIPPLE,
    SOLVED_PAUSE,
  };

  // A color the Area took on, and the Keys it then had. Only for showing it, as
  // presses act on the Area as it is now.
  struct Spread {
    KeySet area;
    uint8_t color;
    uint32_t startedAt;
  };

  // Moves on from every phase whose time is over, and lights the Keys again
  // that were dark for long enough.
  void endTimedPhases(ModeContext &context);
  // Moves on from the phase if its time is over, and returns whether it was.
  bool endPhaseIfOver(ModeContext &context);

  // After a solved Puzzle: the same one as a Second Try, or a new one.
  void showNext(uint32_t appearedAt, RandomSource &random);
  void showNewPuzzle(uint32_t appearedAt, RandomSource &random);
  // As it was first shown.
  void showPuzzle(uint32_t appearedAt);
  const Difficulty &difficulty() const;
  void choosePuzzle(RandomSource &random);
  void chooseColors(RandomSource &random);
  void showHint();
  void press(uint8_t key, uint32_t now);
  void draw(ModeContext &context);
  void drawGrid(Frame &frame, uint32_t now) const;
  // What a Key shows that each new color reaches this long after the press.
  Color shownColor(uint8_t key, uint32_t delay, uint32_t now) const;
  static float levelOf(const Spread &spread, uint32_t now);

  PhaseClock<Phase> clock_;

  uint8_t solved_ = 0;  // how many Puzzles, as far as it can count

  FloodPuzzle puzzle_;
  uint8_t length_ = 0;  // of its Shortest Solution
  uint8_t corner_ = 0;  // where the Area started
  // What the colors of the Puzzle look like, as positions on the rainbow.
  uint8_t positions_[FloodPuzzle::MAXIMUM_COLORS] = {};
  bool isSecondTry_ = false;

  KeySet area_ = 0;  // right now
  // The color it had at first, and then one for each press that counted. Each
  // of those adds a Key, so there cannot be more.
  Spread spreads_[KEY_COUNT] = {};
  uint8_t presses_ = 0;      // that counted, on this Puzzle
  uint8_t lastPressed_ = 0;  // of those
  uint8_t hinted_ = 0;       // the Key of the latest Hint
  bool hadHint_ = false;     // on this Puzzle

  KeySet dark_ = 0;  // those pressed without effect a moment ago
  uint32_t darkSince_[KEY_COUNT] = {};  // only of these

  FloodSolver solver_;
};
