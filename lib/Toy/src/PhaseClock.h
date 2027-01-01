#pragma once

#include <stdint.h>

// Which phase a Mode is in, and since when. `Phase` is the Mode's own list of
// phases; what ends each of them is up to the Mode.
template <typename Phase>
class PhaseClock {
 public:
  Phase phase() const { return phase_; }

  // How many milliseconds ago the phase was due to start.
  uint32_t elapsed(uint32_t now) const { return now - startedAt_; }

  // Starts a phase right now.
  void begin(Phase phase, uint32_t now) {
    phase_ = phase;
    startedAt_ = now;
  }

  // Moves on if the phase has lasted this long, and returns whether it has.
  bool moveOnAfter(uint32_t duration, Phase next, uint32_t now) {
    if (elapsed(now) < duration) return false;
    // Counted from when the phase was due to end, so that late updates do not
    // add up.
    begin(next, startedAt_ + duration);
    return true;
  }

 private:
  Phase phase_ = Phase();  // the first one listed
  uint32_t startedAt_ = 0;
};
