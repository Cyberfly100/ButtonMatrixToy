#pragma once

#include "Brightness.h"
#include "Rainbow.h"

// Keys that light up in their own rainbow color when pressed and then fade out,
// independently of each other.
class KeyFades {
 public:
  explicit KeyFades(uint32_t durationMs) : durationMs_(durationMs) {}

  void clear() {
    for (bool &fading : fading_) fading = false;
  }

  // Starts the fade of a Key, also if it is already fading.
  void press(uint8_t key, uint32_t now) {
    fading_[key] = true;
    pressedAt_[key] = now;
  }

  // What is left of a Key's color, which is OFF once its fade is over. Has to
  // be asked for regularly, as the clock wraps around.
  Color colorOf(uint8_t key, uint32_t now) {
    if (!fading_[key]) return OFF;
    const uint32_t elapsed = now - pressedAt_[key];
    if (elapsed >= durationMs_) {
      fading_[key] = false;
      return OFF;
    }
    const float progress = static_cast<float>(elapsed) / durationMs_;
    return scaled(keyColor(key), fadeOutLevel(progress));
  }

 private:
  uint32_t durationMs_;
  bool fading_[KEY_COUNT] = {};
  uint32_t pressedAt_[KEY_COUNT] = {};
};
