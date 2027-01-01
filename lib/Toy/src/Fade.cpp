#include "Fade.h"

void Fade::start(ModeContext &) { fades_.clear(); }

void Fade::update(ModeContext &context) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    context.frame.keys[key] = fades_.colorOf(key, context.now);
  }
}

void Fade::keyPressed(uint8_t key, ModeContext &context) {
  fades_.press(key, context.now);
  context.frame.keys[key] = fades_.colorOf(key, context.now);
}
