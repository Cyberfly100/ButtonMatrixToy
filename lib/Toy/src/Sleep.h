#pragma once

#include <stdint.h>

#include "Brightness.h"

// When the toy goes to Sleep, how its lights fade out before, and how time
// stands still meanwhile. `now` is always the time the Toy is given, which may
// go on or stop during Sleep.
class Sleep {
 public:
  // How long after the last press the lights start to fade, unless the Mode
  // asks for another time.
  static const uint32_t WAIT_MS = 120000;

  // How long they take until they are dark.
  static const uint32_t FADE_MS = 2000;

  void turnOn() { isOn_ = true; }

  void start(uint32_t now) {
    state_ = State::AWAKE;
    level_ = 1;
    waitingSince_ = now;
    stoodStillFor_ = 0;
  }

  // Ends Sleep or the fade, if it has begun. The wait starts again.
  void keyPressed(uint32_t now) {
    if (!isAwake()) stoodStillFor_ += now - fadingSince_;
    state_ = State::AWAKE;
    level_ = 1;
    waitingSince_ = now;
  }

  // From the start of the fade on, the toy is not awake.
  bool isAwake() const { return state_ == State::AWAKE; }
  // Whether the lights are dark. Stays so however much time goes by, or none.
  bool isAsleep() const { return state_ == State::ASLEEP; }
  // How much of the chosen Brightness is left, up to 1.
  float level() const { return level_; }

  // The time for the Mode and the Menu. It stands still while the toy is not
  // awake, and then goes on from there.
  uint32_t modeTime(uint32_t now) const {
    return (isAwake() ? now : fadingSince_) - stoodStillFor_;
  }

  // Starts the fade if it is due this long after the last press, and returns
  // whether it does.
  bool beginIfDue(uint32_t now, uint32_t wait) {
    if (!isOn_ || !isAwake() || now - waitingSince_ < wait) return false;
    state_ = State::FADING;
    fadingSince_ = waitingSince_ + wait;
    return true;
  }

  void updateFade(uint32_t now) {
    if (state_ != State::FADING) return;
    const uint32_t elapsed = now - fadingSince_;
    if (elapsed < FADE_MS) {
      level_ = fadeOutLevel(static_cast<float>(elapsed) / FADE_MS);
    } else {
      level_ = 0;
      state_ = State::ASLEEP;
    }
  }

 private:
  enum class State { AWAKE, FADING, ASLEEP };

  bool isOn_ = false;
  State state_ = State::AWAKE;
  float level_ = 1;
  uint32_t waitingSince_ = 0;  // the last press, or the start of the toy
  uint32_t fadingSince_ = 0;
  uint32_t stoodStillFor_ = 0;  // in total, until the toy was last woken
};
