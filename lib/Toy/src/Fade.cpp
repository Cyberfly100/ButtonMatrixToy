#include "Fade.h"

#include "Brightness.h"
#include "Rainbow.h"

void Fade::start(ModeContext &) {
  for (bool &fading : fading_) fading = false;
}

void Fade::update(ModeContext &context) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (!fading_[key]) continue;
    const uint32_t elapsed = context.now - pressedAt_[key];
    if (elapsed >= DURATION_MS) {
      fading_[key] = false;
      context.frame.keys[key] = OFF;
    } else {
      const float progress = static_cast<float>(elapsed) / DURATION_MS;
      context.frame.keys[key] = scaled(keyColor(key), fadeOutLevel(progress));
    }
  }
}

void Fade::keyPressed(uint8_t key, ModeContext &context) {
  fading_[key] = true;
  pressedAt_[key] = context.now;
  context.frame.keys[key] = keyColor(key);
}
