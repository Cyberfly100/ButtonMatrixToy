// Going dark after a while without a press, and waking up.

#include <initializer_list>

#include "../ShippedToy.h"

void setUp() {}
void tearDown() {}

// From the last press until the lights start to fade.
static const uint32_t WAIT_MS = 2 * 60 * 1000;
// From then until they are dark.
static const uint32_t FADE_MS = 2000;

static const float LEVELS[] = {0.1f, 0.25f, 0.5f, 1.0f};
static const uint8_t FULL = 4;

// A toy with two stand-in Modes and Sleep turned on.
struct SleepyToy : StandInToy {
  explicit SleepyToy(uint32_t startTime = 0, uint8_t level = FULL)
      : StandInToy(2, startTime, 1, level) {
    toy.turnOnSleep();
  }
};

static void assertLit(const HandheldToy &t, uint8_t level = FULL) {
  TEST_ASSERT_EQUAL_FLOAT(LEVELS[level - 1], t.toy.brightness());
  TEST_ASSERT_FALSE(t.toy.isAsleep());
}

static void assertAsleep(const HandheldToy &t) {
  TEST_ASSERT_EQUAL_FLOAT(0, t.toy.brightness());
  TEST_ASSERT_TRUE(t.toy.isAsleep());
}

// Checks that the lights start to fade after this time, and not before.
static void checkFadeStartsIn(uint32_t duration, HandheldToy &t) {
  t.wait(duration);
  assertLit(t);
  t.wait(1);
  TEST_ASSERT_LESS_THAN_FLOAT(1, t.toy.brightness());
}

void test_lights_fade_after_the_wait_and_then_the_toy_is_asleep() {
  for (uint8_t level = 1; level <= FULL; level++) {
    SleepyToy t(0, level);
    t.wait(WAIT_MS);
    assertLit(t, level);
    float previous = t.toy.brightness();
    for (uint32_t elapsed = 1; elapsed < FADE_MS; elapsed++) {
      t.wait(1);
      TEST_ASSERT_LESS_THAN_FLOAT(previous, t.toy.brightness());
      TEST_ASSERT_GREATER_THAN_FLOAT(0, t.toy.brightness());
      TEST_ASSERT_FALSE(t.toy.isAsleep());
      assertPlaying(1, 0, t);  // what is shown stays, and only gets darker
      previous = t.toy.brightness();
    }
    t.wait(1);
    assertAsleep(t);
  }
}

void test_toy_never_sleeps_unless_sleep_is_turned_on() {
  StandInToy t(2);
  for (uint8_t i = 0; i < 10; i++) {
    t.wait(WAIT_MS);
    assertLit(t);
  }
  t.press(5);
  assertPlaying(1, 1, t);
}

void test_wait_counts_from_the_last_press() {
  SleepyToy t;
  t.wait(WAIT_MS - 1);
  t.press(5);
  t.wait(WAIT_MS - 1);
  t.press(6);
  checkFadeStartsIn(WAIT_MS, t);
}

void test_neither_holding_nor_releasing_a_key_restarts_the_wait() {
  SleepyToy t;
  t.press(5);
  t.press(6);
  t.wait(WAIT_MS - 1000);
  t.release(5);
  checkFadeStartsIn(1000, t);
}

void test_put_off_press_restarts_the_wait_when_it_is_accepted() {
  SleepyToy t;
  t.press(5);
  t.wait(100);
  t.release(5);
  t.wait(10);
  t.press(5);  // accepted once the Key has settled
  checkFadeStartsIn(Toy::DEBOUNCE_MS - 10 + WAIT_MS, t);
}

void test_toy_stays_asleep_however_much_time_goes_by() {
  SleepyToy t;
  t.wait(WAIT_MS + FADE_MS);
  assertAsleep(t);
  for (uint32_t duration : {0u, 1u, WAIT_MS, 0x7FFFFFFFu, 0x80000000u}) {
    t.wait(duration);
    assertAsleep(t);
  }
}

void test_late_update_shows_what_is_due() {
  SleepyToy fading;
  fading.wait(WAIT_MS + FADE_MS - 1);
  TEST_ASSERT_LESS_THAN_FLOAT(0.1f, fading.toy.brightness());
  TEST_ASSERT_FALSE(fading.toy.isAsleep());
  SleepyToy asleep;
  asleep.wait(10 * WAIT_MS);
  assertAsleep(asleep);
}

void test_falling_asleep_survives_the_clock_wrapping_around() {
  // During the wait and during the fade.
  for (uint32_t untilWrap : {1000u, WAIT_MS, WAIT_MS + 1000}) {
    SleepyToy t(-untilWrap);
    checkFadeStartsIn(WAIT_MS, t);
    t.wait(FADE_MS - 2);
    TEST_ASSERT_FALSE(t.toy.isAsleep());
    t.wait(1);
    assertAsleep(t);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_lights_fade_after_the_wait_and_then_the_toy_is_asleep);
  RUN_TEST(test_toy_never_sleeps_unless_sleep_is_turned_on);
  RUN_TEST(test_wait_counts_from_the_last_press);
  RUN_TEST(test_neither_holding_nor_releasing_a_key_restarts_the_wait);
  RUN_TEST(test_put_off_press_restarts_the_wait_when_it_is_accepted);
  RUN_TEST(test_toy_stays_asleep_however_much_time_goes_by);
  RUN_TEST(test_late_update_shows_what_is_due);
  RUN_TEST(test_falling_asleep_survives_the_clock_wrapping_around);
  return UNITY_END();
}
