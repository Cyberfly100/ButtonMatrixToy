#pragma once

#include "Mode.h"

// The toy shows the Target, and the player finds it among other colors.
class Spot : public Mode {
 public:
  static const uint8_t TARGETS = 32;  // to find in a complete Run
  static const uint32_t OPENING_PAUSE_MS = 1000;
  static const uint32_t TARGET_MS = 1000;
  static const uint32_t DARK_GAP_MS = 500;
  // Between the ripple for a Target found and the next Target.
  static const uint32_t FOUND_PAUSE_MS = 500;

  // The distances of the wrong colors from the Target, as in ColorDistance.h.
  // At every range in use, each side of any Target must have such colors.
  static constexpr float STARTING_NEAREST = 25;
  static constexpr float STARTING_FARTHEST = 50;
  static constexpr float MINIMUM_NEAREST = 5;
  static constexpr float MINIMUM_FARTHEST = 10;
  static const uint8_t CLOSER_PERCENT = 7;  // off both, per Target found
  // Between a Target and the previous one.
  static constexpr float MINIMUM_TARGET_CHANGE = 25;
  // How many wrong Keys at least lie on each side of the Target.
  static const uint8_t WRONG_KEYS_PER_SIDE = 3;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  enum class Phase : uint8_t {
    OPENING_PAUSE,
    TARGET,
    DARK_GAP,
    CHOICE,
    RIPPLE,
    FOUND_PAUSE,
    CELEBRATION,
    MISTAKE,
    WAITING,
  };

  void startRun(ModeContext &context);
  // Moves on from every phase whose time is over.
  void endTimedPhases(ModeContext &context);
  // Moves on from the phase if its time is over, and returns whether it was.
  bool endPhaseIfOver(ModeContext &context);
  // Moves on if the phase has lasted this long, and returns whether it has.
  bool moveOnAfter(uint32_t duration, Phase next, uint32_t now);
  void choose(uint8_t key, ModeContext &context);
  void bringColorsCloser();
  // Chooses the next Target and what each Key will show.
  void prepareTurn(RandomSource &random);
  void chooseTarget(RandomSource &random);
  void chooseWrongColors(uint8_t (&wrong)[KEY_COUNT - 1],
                         RandomSource &random) const;
  void draw(ModeContext &context) const;

  Phase phase_ = Phase::OPENING_PAUSE;
  uint32_t phaseStartedAt_ = 0;  // when it was due to start

  uint8_t found_ = 0;  // how many Targets in this Run, which is the score

  // Colors are kept as positions on the rainbow.
  uint8_t target_ = 0;
  uint8_t targetKey_ = 0;
  uint8_t choices_[KEY_COUNT] = {};  // what each Key shows
  float nearest_ = STARTING_NEAREST;
  float farthest_ = STARTING_FARTHEST;
};
