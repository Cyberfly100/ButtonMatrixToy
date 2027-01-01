#pragma once

#include "KeyFades.h"
#include "Mode.h"

// The toy plays back a growing Sequence of Keys, and the player repeats it from
// memory.
class Memory : public Mode {
 public:
  static const uint8_t LONGEST_SEQUENCE = 32;
  static const uint32_t OPENING_PAUSE_MS = 1000;
  // A step is the time Playback takes per Key, including the dark gap. Recall
  // begins without waiting for the gap of the last one.
  static const uint32_t STARTING_STEP_MS = 600;
  static const uint32_t MINIMUM_STEP_MS = 250;
  static const uint32_t SPEED_UP_PERCENT = 5;  // off the step, per added Key
  static const uint32_t LIT_PERCENT = 80;  // of a step; the rest is the gap
  // How long a Key takes to fade after a correct press.
  static const uint32_t PRESS_FADE_MS = 300;
  // Plays when a Sequence is completed.
  static const uint32_t RIPPLE_MS = 500;
  // Plays instead when the longest Sequence is completed.
  static const uint32_t CELEBRATION_MS = 3000;
  // Between the ripple and the next Playback.
  static const uint32_t COMPLETED_PAUSE_MS = 500;
  // A Mistake flashes the grid red, and then the correct Key blinks.
  static const uint32_t MISTAKE_FLASH_MS = 500;
  static const uint8_t MISTAKE_FLASH_BRIGHTNESS = 150;  // of 255
  static const uint32_t BLINK_MS = 500;  // lit for the first half
  static const uint8_t BLINKS = 3;
  // While waiting, the Keys beyond the score pulse dim white.
  static const uint32_t PULSE_MS = 2000;
  static const uint8_t PULSE_MINIMUM_BRIGHTNESS = 5;   // of 255
  static const uint8_t PULSE_MAXIMUM_BRIGHTNESS = 40;  // of 255
  // Of the Keys that count a score above 16. Outshines the rainbow colors, but
  // white at full brightness on every Key would draw about 1 A.
  static const uint8_t BRIGHT_WHITE = 120;  // of 255

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  enum class Phase : uint8_t {
    OPENING_PAUSE,
    PLAYBACK,
    RECALL,
    RIPPLE,
    COMPLETED_PAUSE,
    CELEBRATION,
    MISTAKE,
    WAITING,
  };

  void startRun(ModeContext &context);
  // How long a Key is lit in each step of Playback.
  uint32_t litMs() const;
  // Moves on from every phase whose time is over.
  void endTimedPhases(ModeContext &context);
  // Moves on from the phase if its time is over, and returns whether it was.
  bool endPhaseIfOver(ModeContext &context);
  // Moves on if the phase has lasted this long, and returns whether it has.
  bool moveOnAfter(uint32_t duration, Phase next, uint32_t now);
  void addKey(RandomSource &random);
  void speedUp();
  void recall(uint8_t key, ModeContext &context);
  void draw(ModeContext &context);
  void drawPlayback(ModeContext &context) const;
  void drawRipple(ModeContext &context) const;
  void drawCelebration(ModeContext &context) const;
  void drawPresses(ModeContext &context);
  void drawMistake(ModeContext &context) const;
  void drawScore(ModeContext &context) const;

  Phase phase_ = Phase::OPENING_PAUSE;
  uint32_t phaseStartedAt_ = 0;  // when it was due to start

  uint8_t sequence_[LONGEST_SEQUENCE] = {};
  uint8_t length_ = 0;
  uint8_t recalled_ = 0;  // how many of its Keys have been repeated
  uint32_t stepMs_ = STARTING_STEP_MS;
  uint8_t score_ = 0;  // the length of the longest Sequence completed

  KeyFades presses_{PRESS_FADE_MS};  // the correct ones
};
