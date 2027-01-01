// What the tests of Modes with a Panel share: knowing one, emptying it, and
// checks of what those Modes show in the same way.
#pragma once

#include <algorithm>

#include "HandheldToy.h"
#include "PerceivedColor.h"
#include "RunChecks.h"

// What the player knows about a Panel having seen all its colors. Checks that
// it has eight colors on two Keys each.
struct Look {
  Color colors[KEY_COUNT];
  uint8_t partners[KEY_COUNT];

  // Of a Panel that shows all its colors right now.
  explicit Look(const HandheldToy &t) : Look(t.toy.frame().keys) {}

  explicit Look(const Color (&seen)[KEY_COUNT]) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      colors[key] = seen[key];
      rainbowPosition(colors[key]);  // which checks that it is lit
      partners[key] = KEY_COUNT;
      for (uint8_t other = 0; other < KEY_COUNT; other++) {
        if (other == key || seen[other] != seen[key]) continue;
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, partners[key], "third Key");
        partners[key] = other;
      }
      TEST_ASSERT_TRUE_MESSAGE(partners[key] != KEY_COUNT, "no Partner");
    }
  }

  // The closest distance between any two of the colors.
  double closest() const {
    double result = 1000;
    for (uint8_t a = 0; a < KEY_COUNT; a++) {
      for (uint8_t b = 0; b < a; b++) {
        if (partners[a] == b) continue;
        result = fmin(result, perceivedDistance(colors[a], colors[b]));
      }
    }
    return result;
  }
};

// A Key that is neither the given one nor its Partner. Different ones, which
// are not Partners either, for different numbers from 0 to 6.
inline uint8_t wrongKey(const Look &look, uint8_t key, uint8_t number = 0) {
  for (uint8_t other = 0;; other++) {
    TEST_ASSERT_LESS_THAN_UINT8(KEY_COUNT, other);
    if (other == key || other == look.partners[key]) continue;
    if (other < look.partners[other] && number-- == 0) return other;
  }
}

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

// Checks that two Partners, matched right now, go dark within 300 ms.
inline void checkFadingOut(HandheldToy &t, const Look &look, uint8_t key) {
  double previous[2] = {1, 1};
  for (uint16_t elapsed = 0; elapsed < 300; elapsed++) {
    const uint8_t keys[2] = {key, look.partners[key]};
    for (uint8_t i = 0; i < 2; i++) {
      const double level = brightness(look.colors[keys[i]], t.key(keys[i]));
      TEST_ASSERT_TRUE_MESSAGE(level <= previous[i], "gets brighter");
      if (elapsed == 50) TEST_ASSERT_TRUE_MESSAGE(level > 0.1, "no fade");
      previous[i] = level;
    }
    t.wait(1);
  }
  assertColor(OFF, t.key(key));
  assertColor(OFF, t.key(look.partners[key]));
}

static const uint32_t RIPPLE_MS = 1000;

// Empties a Panel, and returns the last Key pressed if it was full. Each number
// gives a different order. Lets each two Keys settle, as tapping all corners at
// once would open the Menu.
inline uint8_t emptyPanel(HandheldToy &t, const Look &look, uint8_t order = 0) {
  bool done[KEY_COUNT] = {};
  uint8_t last = KEY_COUNT;
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const uint8_t key = (i + order) % KEY_COUNT;
    if (done[key]) continue;
    if (last != KEY_COUNT) t.settle();
    last = look.partners[key];
    done[key] = done[last] = true;
    t.tap(key);
    t.tap(last);
  }
  return last;
}

// Whether a Key shows a rainbow color at full strength, as only a Key that is
// neither fading nor dark does.
inline bool isFullyLit(const Color &color) {
  return color.r + color.g + color.b == 255;
}

// Checks the rainbow ripple up to its last moment, for a Panel that was emptied
// right now by pressing this Key last.
inline void checkEmptiedRipple(HandheldToy &t, const Look &look, uint8_t last) {
  uint16_t litAt[KEY_COUNT] = {};
  bool reddish[KEY_COUNT] = {};
  bool greenish[KEY_COUNT] = {};
  bool bluish[KEY_COUNT] = {};
  for (uint16_t elapsed = 1; elapsed < RIPPLE_MS; elapsed++) {
    t.wait(1);
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      const Color color = t.key(i);
      if (!isFullyLit(color)) {
        // What the ripple does not cover fades out, as after every match.
        if (elapsed < 300 && litAt[i] == 0) {
          brightness(look.colors[i], color);
        } else {
          assertColor(OFF, color);
        }
        continue;
      }
      rainbowPosition(color);
      if (litAt[i] == 0) litAt[i] = elapsed;
      if (color.r > 150) reddish[i] = true;
      if (color.g > 150) greenish[i] = true;
      if (color.b > 150) bluish[i] = true;
    }
  }
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    TEST_ASSERT_TRUE(reddish[i] && greenish[i] && bluish[i]);
  }
  checkSpreading(litAt, last);
}
