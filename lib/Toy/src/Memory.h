#pragma once

#include "Mode.h"

// The toy plays back a growing Sequence of Keys, and the player repeats it from
// memory.
class Memory : public Mode {
 public:
  static const uint8_t LONGEST_SEQUENCE = 32;
  static const uint32_t OPENING_PAUSE_MS = 1000;
  // A step is the time Playback takes per Key, including the dark gap.
  static const uint32_t STARTING_STEP_MS = 600;
  static const uint32_t MINIMUM_STEP_MS = 250;
  static const uint32_t SPEED_UP_PERCENT = 5;  // off the step, per added Key
  static const uint32_t LIT_PERCENT = 80;  // of a step; the rest is the gap
  // How long a Key takes to fade after a correct press.
  static const uint32_t PRESS_FADE_MS = 300;
  // Between completing a Sequence and the next Playback.
  static const uint32_t COMPLETED_PAUSE_MS = 500;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  enum class Phase : uint8_t {
    OPENING_PAUSE,
    PLAYBACK,
    RECALL,
    COMPLETED_PAUSE,
  };

  void startRun(ModeContext &context);
  // Moves on from every phase whose time is over.
  void endTimedPhases(ModeContext &context);
  void addKey(RandomSource &random);
  void speedUp();
  void recall(uint8_t key, ModeContext &context);
  void draw(ModeContext &context);
  void drawPlayback(ModeContext &context) const;
  void drawPresses(ModeContext &context);

  Phase phase_ = Phase::OPENING_PAUSE;
  uint32_t phaseStartedAt_ = 0;  // when it was due to start

  uint8_t sequence_[LONGEST_SEQUENCE] = {};
  uint8_t length_ = 0;
  uint8_t recalled_ = 0;  // how many of its Keys have been repeated
  uint32_t stepMs_ = STARTING_STEP_MS;

  // The Keys fading after a correct press.
  bool fading_[KEY_COUNT] = {};
  uint32_t pressedAt_[KEY_COUNT] = {};
};
