#pragma once

#include "KeyFades.h"
#include "KeySet.h"
#include "Mode.h"
#include "PhaseClock.h"

// The player turns one Puzzle after another dark, where each press flips a Key
// and its direct neighbors.
class LightsOut : public Mode {
 public:
  // The first Puzzles take one press. Every so many solved ones, they take one
  // more, up to the most that any can take.
  static const uint8_t PUZZLES_PER_LENGTH = 2;
  static const uint8_t MAXIMUM_LENGTH = 7;
  // After those, any length from here up to the maximum.
  static const uint8_t MIXED_MINIMUM_LENGTH = 5;

  static const uint32_t FADE_MS = 200;  // of Keys that go dark

  static const uint32_t HINT_AFTER_MS = 30000;  // without a press
  // The Key of the Hint breathes between its own look and a dim white.
  static const uint32_t HINT_BREATH_MS = 1500;
  static const uint8_t HINT_WHITE = 40;  // of 255

  // Between the ripple for a solved Puzzle and the next one.
  static const uint32_t SOLVED_PAUSE_MS = 500;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  enum class Phase : uint8_t {
    PLAYING,  // since the last press or since the Puzzle appeared
    HINT,     // until a press
    RAINBOW_RIPPLE,
    GREEN_RIPPLE,
    SOLVED_PAUSE,
  };

  // Moves on from every phase whose time is over.
  void endTimedPhases(ModeContext &context);
  // Moves on from the phase if its time is over, and returns whether it was.
  bool endPhaseIfOver(ModeContext &context);
  void showNewPuzzle(RandomSource &random);
  uint8_t chooseLength(RandomSource &random) const;
  void press(uint8_t key, uint32_t now);
  void showHint();
  void flip(uint8_t key, uint32_t now);
  void draw(ModeContext &context);

  PhaseClock<Phase> clock_;

  uint8_t solved_ = 0;  // how many Puzzles, up to where the length is mixed

  KeySet puzzle_ = 0;   // the lit Keys as first shown, or none before the first
  uint8_t length_ = 0;  // of its Shortest Solution
  KeySet lit_ = 0;      // right now
  uint8_t color_ = 0;   // of all lit Keys, as a position on the rainbow
  KeyFades fades_{FADE_MS};

  // A solution of the grid as it is now, but not always with the fewest
  // presses.
  KeySet solution_ = 0;
  uint8_t hinted_ = 0;    // the Key of the latest Hint
  bool hadHint_ = false;  // on this Puzzle
  uint32_t presses_ = 0;  // on this Puzzle
  uint8_t lastPressed_ = 0;
};
