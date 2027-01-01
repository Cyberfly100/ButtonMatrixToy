#pragma once

#include "Mode.h"

// A Snake wanders the grid by itself, one Key at a time.
class Snake : public Mode {
 public:
  static const uint8_t LENGTH = 3;  // the Head and the Body, 2 to 4 Keys
  static const uint32_t STARTING_STEP_MS = 600;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  void step(RandomSource &random);
  bool occupies(uint8_t key) const;
  void draw(Frame &frame) const;

  uint8_t keys_[LENGTH] = {};  // from the Head to the end of the Body
  uint32_t steppedAt_ = 0;  // when the latest step was due
};
