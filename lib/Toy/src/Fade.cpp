#include "Fade.h"

#include <math.h>

#include "Rainbow.h"

// How sharply the fade drops at first; higher is sharper.
static const float STEEPNESS = 4.0f;

// Brightness from 1 to 0 over the duration of the fade. The exponential curve
// is shifted down slightly so that it actually reaches 0 instead of cutting off.
static float levelAfter(uint32_t elapsed) {
  const float progress = static_cast<float>(elapsed) / Fade::DURATION_MS;
  const float end = expf(-STEEPNESS);
  return (expf(-STEEPNESS * progress) - end) / (1.0f - end);
}

static Color scaled(const Color &color, float level) {
  return {static_cast<uint8_t>(lroundf(color.r * level)),
          static_cast<uint8_t>(lroundf(color.g * level)),
          static_cast<uint8_t>(lroundf(color.b * level))};
}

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
      context.frame.keys[key] = scaled(keyColor(key), levelAfter(elapsed));
    }
  }
}

void Fade::keyPressed(uint8_t key, ModeContext &context) {
  fading_[key] = true;
  pressedAt_[key] = context.now;
  context.frame.keys[key] = keyColor(key);
}
