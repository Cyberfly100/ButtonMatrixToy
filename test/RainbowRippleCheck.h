// Checks of the rainbow ripple, and of Keys that fade while it spreads.
#pragma once

#include <algorithm>

#include "HandheldToy.h"
#include "PerceivedColor.h"
#include "RunChecks.h"

static const uint32_t RIPPLE_MS = 1000;

inline uint8_t strength(const Color &color) {
  return std::max(color.r, std::max(color.g, color.b));
}

// Checks that a Key shows this color, but maybe darker. Returns how bright it
// is, from 0 to 1.
inline double brightness(const Color &full, const Color &shown) {
  const double level = static_cast<double>(strength(shown)) / strength(full);
  TEST_ASSERT_TRUE_MESSAGE(fabs(full.r * level - shown.r) <= 1, "red");
  TEST_ASSERT_TRUE_MESSAGE(fabs(full.g * level - shown.g) <= 1, "green");
  TEST_ASSERT_TRUE_MESSAGE(fabs(full.b * level - shown.b) <= 1, "blue");
  return level;
}

// Whether a Key shows a rainbow color at full strength, as only a Key that is
// neither fading nor dark does.
inline bool isFullyLit(const Color &color) {
  return color.r + color.g + color.b == 255;
}

// Checks the rainbow ripple up to its last moment. The press that started it
// was right now. Until the ripple comes, what is left of these colors may fade
// out for this long.
inline void checkRainbowRipple(HandheldToy &t, uint8_t center,
                               const Color (&colors)[KEY_COUNT],
                               uint16_t fadeMs) {
  uint16_t litAt[KEY_COUNT] = {};
  RainbowWatch seen;
  for (uint16_t elapsed = 1; elapsed < RIPPLE_MS; elapsed++) {
    t.wait(1);
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      const Color color = t.key(i);
      if (!isFullyLit(color)) {
        if (elapsed < fadeMs && litAt[i] == 0) {
          brightness(colors[i], color);
        } else {
          assertColor(OFF, color);
        }
        continue;
      }
      rainbowPosition(color);
      if (litAt[i] == 0) litAt[i] = elapsed;
      seen.note(i, color);
    }
  }
  seen.checkEveryKey();
  checkSpreading(litAt, center);
}
