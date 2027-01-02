// Checks of what several Modes show in the same way, above all at the end of a
// Run.
#pragma once

#include "HandheldToy.h"

static const uint32_t MISTAKE_DISPLAY_MS = 2000;
static const uint32_t CELEBRATION_MS = 3000;

// Checks that all Keys are red and nothing else.
inline void checkAllRed(const HandheldToy &t) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(0, t.key(i).r, "not red");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, t.key(i).g, "green");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, t.key(i).b, "blue");
  }
}

// Checks the two seconds after a Mistake, which has to have been made right
// now: a red flash, and then the correct Key blinking three times in the given
// color.
inline void checkMistakeDisplay(HandheldToy &t, uint8_t correct, Color color) {
  checkAllRed(t);
  t.wait(250);
  checkAllRed(t);
  t.wait(250);
  for (uint8_t blink = 0; blink < 3; blink++) {
    for (uint16_t elapsed = 0; elapsed < 250; elapsed++) {
      TEST_ASSERT_EQUAL_UINT8(correct, t.litKey());
      assertColor(color, t.key(correct));
      t.wait(1);
    }
    t.waitInTheDark(249);
    t.wait(1);
  }
}

inline void checkBrightWhite(const Color &color) {
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(100, color.r, "not bright");
  TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(200, color.r, "draws too much current");
  assertColor({color.r, color.r, color.r}, color);
}

// Follows the dim white light that Keys pulse in. It cannot be seen all the
// time if the only such Key also blinks.
struct PulseWatch {
  uint8_t dimmest = 255;
  uint8_t brightest = 0;
  uint16_t turns = 0;
  bool rising = true;
  uint8_t previous = 0;
  uint32_t seenAt = 0;  // 0 if never

  void note(uint8_t level, uint32_t at) {
    if (seenAt != 0 && at - seenAt == 1) {
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(1, previous, level, "an abrupt change");
      if (level != previous && (level > previous) != rising) {
        rising = !rising;
        turns++;
      }
    }
    if (level < dimmest) dimmest = level;
    if (level > brightest) brightest = level;
    previous = level;
    seenAt = at;
  }
  void check() const {
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(0, dimmest, "goes dark");
    TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(64, brightest, "not dim");
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(dimmest + 15, brightest, "no pulse");
    TEST_ASSERT_GREATER_THAN_UINT16_MESSAGE(4, turns, "no repeated pulse");
  }
};

// Checks a color that Keys share when they count a score above 16: as strong as
// the rainbow colors, and never white.
inline void checkRainbowColor(const Color &color) {
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(255, color.r + color.g + color.b, "level");
  TEST_ASSERT_TRUE_MESSAGE(color.r == 0 || color.g == 0 || color.b == 0,
                           "whitish");
}

// Follows the color that Keys change to together.
struct ColorCycleWatch {
  Color previous = OFF;
  uint32_t seenAt = 0;  // 0 if never
  bool reddish = false;
  bool greenish = false;
  bool bluish = false;

  void note(const Color &color, uint32_t at) {
    checkRainbowColor(color);
    if (seenAt == at) assertColor(previous, color);  // of another Key
    if (seenAt != 0 && at - seenAt == 1) {
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(3, previous.r, color.r, "red jumps");
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(3, previous.g, color.g, "green jumps");
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(3, previous.b, color.b, "blue jumps");
    }
    reddish |= color.r > 200;
    greenish |= color.g > 200;
    bluish |= color.b > 200;
    previous = color;
    seenAt = at;
  }
  void check() const {
    TEST_ASSERT_TRUE_MESSAGE(reddish && greenish && bluish, "does not change");
  }
};

// Checks the score screen for ten seconds, which has to have appeared right
// now. Up to 16, that many Keys are lit in their rainbow colors and the others
// pulse dim white together. Above, all are lit, and those that change color
// together count on.
// The Key of the Best Score blinks, if there is one.
inline void checkScoreScreen(HandheldToy &t, uint8_t score, uint8_t best) {
  const uint8_t bestKey = (best - 1) % KEY_COUNT;
  PulseWatch pulse;
  ColorCycleWatch cycle;
  for (uint32_t elapsed = 0; elapsed < 10000; elapsed++) {
    const bool blinks = best > 0 && elapsed % 1000 < 500;
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      const Color color = t.key(key);
      if (blinks && key == bestKey) {
        if (score == best) {
          assertColor(OFF, color);
        } else if (best > 16) {
          cycle.note(color, elapsed + 1);
        } else {
          assertColor(GRADIENT[key], color);
        }
      } else if (key + 16 < score) {
        cycle.note(color, elapsed + 1);
      } else if (key < score) {
        assertColor(GRADIENT[key], color);
      } else {
        assertColor({color.r, color.r, color.r}, color);
        if (pulse.seenAt == elapsed + 1) {
          TEST_ASSERT_EQUAL_UINT8_MESSAGE(pulse.previous, color.r, "apart");
        }
        pulse.note(color.r, elapsed + 1);
      }
    }
    t.wait(1);
  }
  if (score < 16) pulse.check();
  if (score > 17 || best > 17) cycle.check();
}

// Checks that Keys light up in the order of their distance from the center.
inline void checkSpreading(const uint16_t (&litAt)[KEY_COUNT], uint8_t center) {
  for (uint8_t a = 0; a < KEY_COUNT; a++) {
    for (uint8_t b = 0; b < KEY_COUNT; b++) {
      if (distanceSquared(center, a) < distanceSquared(center, b)) {
        TEST_ASSERT_LESS_THAN_UINT16(litAt[b], litAt[a]);
      }
    }
  }
}

// Checks the green ripple up to its last moment. The press that started it was
// right now, and its Key may still fade in its own color for this long.
inline void checkGreenRipple(HandheldToy &t, uint8_t center,
                             uint16_t centerFadeMs = 0) {
  uint16_t litAt[KEY_COUNT] = {};
  uint8_t brightest[KEY_COUNT] = {};
  for (uint16_t elapsed = 1; elapsed < 500; elapsed++) {
    t.wait(1);
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      const Color color = t.key(i);
      if (color == OFF) continue;
      const bool fading = i == center && elapsed < centerFadeMs;
      if (!fading) assertColor({0, color.g, 0}, color);
      if (litAt[i] == 0) litAt[i] = elapsed;
      if (color.g > brightest[i]) brightest[i] = color.g;
    }
  }
  for (uint8_t green : brightest) {
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(200, green, "not reached");
  }
  checkSpreading(litAt, center);
}

// Notes which parts of the rainbow each Key has shown.
struct RainbowWatch {
  bool reddish[KEY_COUNT] = {};
  bool greenish[KEY_COUNT] = {};
  bool bluish[KEY_COUNT] = {};

  void note(uint8_t key, const Color &color) {
    if (color.r > 150) reddish[key] = true;
    if (color.g > 150) greenish[key] = true;
    if (color.b > 150) bluish[key] = true;
  }
  void checkEveryKey() const {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      TEST_ASSERT_TRUE(reddish[i] && greenish[i] && bluish[i]);
    }
  }
};

// Checks the celebration, which has to have begun right now: a big rainbow that
// spreads from a Key. What that Key shows at first may be left from a press.
inline void checkCelebration(HandheldToy &t, uint8_t center) {
  uint16_t litAt[KEY_COUNT] = {};
  RainbowWatch seen;
  uint16_t allLit = 0;
  for (uint16_t elapsed = 1; elapsed < CELEBRATION_MS; elapsed++) {
    t.wait(1);
    uint8_t lit = 0;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      const Color color = t.key(i);
      if (color == OFF) continue;
      lit++;
      if (litAt[i] == 0 && i != center) litAt[i] = elapsed;
      seen.note(i, color);
    }
    if (lit == KEY_COUNT) allLit++;
  }
  seen.checkEveryKey();
  // The ripple never lights the whole grid.
  TEST_ASSERT_GREATER_THAN_UINT16(1000, allLit);
  checkSpreading(litAt, center);
}

inline void assertSameFrame(const HandheldToy &expected, const HandheldToy &t) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    assertColor(expected.key(i), t.key(i));
  }
}

// Presses all Keys but one corner, as all four would open the Menu, over and
// over for some time, and checks that this changes nothing compared to a toy
// that is left alone.
inline void checkPressesIgnored(HandheldToy &t, HandheldToy &untouched,
                                uint32_t duration) {
  for (uint32_t i = 0; i < duration; i++) {
    t.tap(i % 15);
    assertSameFrame(untouched, t);
    t.wait(1);
    untouched.wait(1);
    assertSameFrame(untouched, t);
  }
}
