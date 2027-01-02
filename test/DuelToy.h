// A toy in Duel, and the hands of both players.
#pragma once

#include "RunChecks.h"
#include "ShippedToy.h"

static const uint8_t DUEL = 10;  // its number as a Mode

// What is likely to be tuned on the board, as the players are to experience it.
static const uint32_t READY_MS = 1000;
static const uint32_t SHORTEST_WAIT_MS = 2000;
static const uint32_t SHORTEST_WAIT_WITH_FAKES_MS = 3000;
static const uint32_t LONGEST_WAIT_MS = 8000;
static const uint8_t MOST_FAKES = 2;  // in one Bout
// Of the Bouts, by their number of Fakes.
static const double SHARES[MOST_FAKES + 1] = {0.5, 0.25, 0.25};
static const uint32_t FAKE_MS = 300;
static const uint32_t FAKE_GAP_MS = 500;  // at least, before and after each
// After the first press. One of the other player makes a tie until just before.
static const uint32_t TIE_MS = 5;
static const uint32_t RESULT_MS = 500;
static const uint32_t POINTS_MS = 1500;
static const uint32_t SIGNAL_MS = 3000;  // until a break, if nobody presses
static const uint8_t WINNING_POINTS = 5;

static const Color SIGNAL = {0, 255, 0};
static const Color WHITE = {120, 120, 120};
static const Color RED = {255, 0, 0};
static const Color FAKES[] = {RED, {150, 0, 210}, WHITE};
static const uint8_t FAKE_COLORS = 3;
static const Color BLUE = {0, 0, 255};
static const Color YELLOW = {255, 200, 0};
static const Color SOFT_BLUE = {0, 0, 31};
static const Color SOFT_YELLOW = {31, 24, 0};

static const uint8_t LEFT_KEYS[] = {0, 1, 4, 5, 8, 9, 12, 13};
static const uint8_t RIGHT_KEYS[] = {2, 3, 6, 7, 10, 11, 14, 15};
// Those that are lit for the points, in this order.
static const uint8_t LEFT_POINTS[WINNING_POINTS] = {0, 1, 4, 5, 8};
static const uint8_t RIGHT_POINTS[WINNING_POINTS] = {3, 2, 7, 6, 11};
// Where the celebration starts if a False Start brings the last point.
static const uint8_t LEFT_MIDDLE = 4;
static const uint8_t RIGHT_MIDDLE = 7;
// One Key of each player that is not a corner, for when it does not matter.
static const uint8_t LEFT_KEY = 5;
static const uint8_t RIGHT_KEY = 6;

inline bool isLeft(uint8_t key) { return key % 4 < 2; }

// Powered on with Duel as the saved Mode.
struct DuelToy : ShippedToy {
  explicit DuelToy(uint32_t seed, uint32_t startTime = 0)
      : ShippedToy(DUEL, seed, startTime) {
    wait(0);
  }

  bool isAll(const Color &color) const {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (key(i) != color) return false;
    }
    return true;
  }
  // Until the first Bout begins, from getting ready.
  void getBothReady() {
    tap(LEFT_KEY);
    tap(RIGHT_KEY);
    wait(READY_MS);
  }
};

inline void checkHalves(const HandheldToy &t, Color left, Color right) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    assertColor(isLeft(i) ? left : right, t.key(i));
  }
}

// Checks that the points are shown, over this color on the other Keys.
inline void checkPoints(const HandheldToy &t, uint8_t left, uint8_t right,
                        Color leftRest = OFF, Color rightRest = OFF) {
  Color expected[KEY_COUNT];
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    expected[i] = isLeft(i) ? leftRest : rightRest;
  }
  for (uint8_t i = 0; i < left; i++) expected[LEFT_POINTS[i]] = BLUE;
  for (uint8_t i = 0; i < right; i++) expected[RIGHT_POINTS[i]] = YELLOW;
  for (uint8_t i = 0; i < KEY_COUNT; i++) assertColor(expected[i], t.key(i));
}

// Checks the result, which has to have appeared right now, and then the points
// until the next Bout begins.
inline void checkResult(HandheldToy &t, Color left, Color right,
                        uint8_t leftPoints, uint8_t rightPoints) {
  for (uint32_t elapsed = 0; elapsed < RESULT_MS; elapsed++) {
    checkHalves(t, left, right);
    t.wait(1);
  }
  for (uint32_t elapsed = 0; elapsed < POINTS_MS; elapsed++) {
    checkPoints(t, leftPoints, rightPoints);
    t.wait(1);
  }
  TEST_ASSERT_TRUE_MESSAGE(t.isDark(), "no next Bout");
}

// What the players saw before a Signal. Times count from the start of the Bout.
struct SeenWait {
  struct Fake {
    uint32_t from;
    uint32_t until;
    Color color;
  };
  uint32_t duration = 0;
  uint8_t fakes = 0;
  Fake fake[MOST_FAKES] = {};
};

// Waits for the Signal from the start of a Bout, which is right now. Checks
// that all Keys always look the same.
inline SeenWait waitForSignal(DuelToy &t) {
  SeenWait seen;
  Color previous = OFF;
  TEST_ASSERT_TRUE_MESSAGE(t.isDark(), "no start of a Bout");
  while (!t.isAll(SIGNAL)) {
    const Color color = t.key(0);
    TEST_ASSERT_TRUE_MESSAGE(t.isAll(color), "different Keys");
    if (color != previous) {
      if (previous != OFF) seen.fake[seen.fakes - 1].until = seen.duration;
      if (color != OFF) {
        TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(MOST_FAKES, seen.fakes, "Fakes");
        seen.fake[seen.fakes++] = {seen.duration, 0, color};
      }
      previous = color;
    }
    t.wait(1);
    seen.duration++;
    TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(20000, seen.duration, "no Signal");
  }
  TEST_ASSERT_TRUE_MESSAGE(previous == OFF, "a Fake before the Signal");
  return seen;
}

// Lets a player win a Bout, which begins right now, and waits for the next one.
inline void winBout(DuelToy &t, uint8_t key) {
  waitForSignal(t);
  t.tap(key);
  t.wait(TIE_MS + RESULT_MS + POINTS_MS);
}

// Plays from getting ready until the players have these points, at the start of
// the next Bout.
inline void playTo(DuelToy &t, uint8_t left, uint8_t right) {
  t.getBothReady();
  for (uint8_t i = 0; i < left; i++) winBout(t, LEFT_KEY);
  for (uint8_t i = 0; i < right; i++) winBout(t, RIGHT_KEY);
}
