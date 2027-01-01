#pragma once

#include "KeyFades.h"
#include "Mode.h"
#include "Panel.h"
#include "PhaseClock.h"

// The player empties a Panel whose colors are hidden until pressed.
class Memory : public Mode {
 public:
  // Between every two colors, as in ColorDistance.h. Panel.h tells which
  // distances are possible.
  static constexpr float COLOR_DISTANCE = 17;

  // The white of the hidden Keys. Clearly darker than a color, while even all
  // of them together draw only about a quarter of a Panel's current.
  static const uint8_t HIDDEN_BRIGHTNESS = 20;  // of 255

  // An Avoidable Mismatch costs one point.
  static const uint8_t STARTING_SCORE = 16;

  static const uint32_t MATCH_FADE_MS = 300;
  static const uint32_t MISMATCH_MS = 1000;  // unless a press cuts it short

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;
  uint8_t highestPossibleScore() const override { return STARTING_SCORE; }

 private:
  enum class Phase : uint8_t {
    FIRST_KEY,   // waiting for it, with all colors hidden
    SECOND_KEY,  // waiting for it, while the first one shows
    MISMATCH,    // both show
    RIPPLE,      // the Panel is empty
    WAITING,     // the score shows until a Key is pressed
  };

  void startRun(ModeContext &context);
  // Moves on from the phase if its time is over.
  void endTimedPhase(ModeContext &context);
  void choose(uint8_t key, ModeContext &context);
  void chooseSecond(uint8_t key, ModeContext &context);
  void match(uint8_t key, ModeContext &context);
  // Whether a Mismatch of the first Key with this one is an Avoidable Mismatch.
  // Only right as long as the two are not marked as seen for this turn.
  bool isAvoidable(uint8_t second) const;
  void draw(ModeContext &context);
  bool isShowing(uint8_t key) const;

  PhaseClock<Phase> clock_;

  Panel panel_;
  uint8_t first_ = 0;      // of this turn; not in FIRST_KEY
  uint8_t second_ = 0;     // only in MISMATCH
  uint8_t emptiedBy_ = 0;  // the last Key pressed on the Panel

  // The Keys in play that showed their colors in an earlier turn of this Run.
  bool seen_[KEY_COUNT] = {};
  uint8_t score_ = STARTING_SCORE;

  KeyFades matches_{MATCH_FADE_MS};
};
