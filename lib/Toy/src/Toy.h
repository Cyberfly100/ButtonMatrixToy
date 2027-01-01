#pragma once

#include <stdint.h>

#include "Frame.h"
#include "Mode.h"
#include "RandomSource.h"

// The hardware-independent core of the toy: Key events and the current time
// go in, the colors of the Keys come out.
class Toy {
 public:
  // `modes` is the ordered list of Modes and must outlive the Toy. A Mode's
  // position in it determines its number. `seed` determines all randomness.
  Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed);

  void start(uint32_t now);
  void keyPressed(uint8_t key, uint32_t now);
  void keyReleased(uint8_t key, uint32_t now);
  void update(uint32_t now);

  const Frame &frame() const { return frame_; }

 private:
  void startCurrentMode(uint32_t now);

  Mode *const *modes_;
  uint8_t modeCount_;
  uint8_t current_ = 0;
  Frame frame_ = {};
  RandomSource random_;
};
