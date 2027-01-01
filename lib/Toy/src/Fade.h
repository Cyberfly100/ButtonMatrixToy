#pragma once

#include "KeyFades.h"
#include "Mode.h"

// Pressed Keys light up in their own rainbow color and fade out.
class Fade : public Mode {
 public:
  static const uint32_t DURATION_MS = 1000;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  KeyFades fades_{DURATION_MS};
};
