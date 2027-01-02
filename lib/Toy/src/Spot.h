#pragma once

#include "Mode.h"
#include "PhaseClock.h"
#include "Run.h"

// The toy shows the Target, and the player finds it among other colors.
class Spot : public Mode {
 public:
  static const uint8_t TARGETS = 32;  // to find in a complete Run
  static const uint32_t OPENING_PAUSE_MS = 1000;
  static const uint32_t TARGET_MS = 1000;
  static const uint32_t DARK_GAP_MS = 500;
  // Between the ripple for a Target found and the next Target.
  static const uint32_t FOUND_PAUSE_MS = 500;

  // Between every two colors of a turn, as in ColorDistance.h.
  static constexpr float STARTING_DISTANCE = 25;
  static constexpr float MINIMUM_DISTANCE = 5;
  static const uint8_t CLOSER_PERCENT = 12;  // off it, per Target found

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;
  uint8_t highestPossibleScore() const override { return TARGETS; }

 private:
  enum class Phase : uint8_t {
    OPENING_PAUSE,
    TARGET,
    DARK_GAP,
    CHOICE,  // stays once the Run is over
    RIPPLE,
    FOUND_PAUSE,
  };

  void startRun(ModeContext &context);
  // Moves on from every phase whose time is over.
  void endTimedPhases(ModeContext &context);
  // Moves on from the phase if its time is over, and returns whether it was.
  bool endPhaseIfOver(ModeContext &context);
  void choose(uint8_t key, ModeContext &context);
  void bringColorsCloser();
  // Chooses the next Target and what each Key will show.
  void prepareTurn(RandomSource &random);
  // Chooses the next Target and the other colors of its turn. Puts the Target
  // first, and returns how many colors there are, which is at least four.
  uint8_t chooseColors(uint8_t (&colors)[KEY_COUNT], RandomSource &random);
  void draw(ModeContext &context);

  Run run_;
  PhaseClock<Phase> clock_;

  uint8_t found_ = 0;  // how many Targets in this Run, which is the score

  // Colors are kept as positions on the rainbow.
  uint8_t target_ = 0;
  uint8_t targetKey_ = 0;
  uint8_t choices_[KEY_COUNT] = {};  // what each Key shows
  float distance_ = STARTING_DISTANCE;
};
