// Going dark after a while without a press, and waking up.

#include <initializer_list>

#include "../PaintToy.h"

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

// From the last press until a moment at which a press only wakes the toy: as
// the fade starts, during it, as it ends, and long after.
static const uint32_t WAKING_TIMES[] = {WAIT_MS, WAIT_MS + FADE_MS / 2,
                                        WAIT_MS + FADE_MS, 50 * WAIT_MS};

void test_waking_press_brings_the_lights_back_at_once_and_does_not_count() {
  for (uint8_t level = 1; level <= FULL; level++) {
    for (uint32_t time : WAKING_TIMES) {
      SleepyToy t(0, level);
      t.press(5);
      t.settle();
      t.release(5);
      t.wait(time - Toy::DEBOUNCE_MS);
      t.press(6);
      assertLit(t, level);
      t.wait(0);
      assertLit(t, level);
      assertPlaying(1, 1, t);
      t.settle();
      t.release(6);
      t.settle();
      t.press(6);
      assertPlaying(1, 2, t);
    }
  }
}

void test_waking_press_restarts_the_wait() {
  for (uint32_t time : WAKING_TIMES) {
    SleepyToy t;
    t.wait(time);
    t.press(6);
    checkFadeStartsIn(WAIT_MS, t);
  }
}

void test_press_that_comes_before_a_late_update_only_wakes_the_toy() {
  for (uint32_t time : WAKING_TIMES) {
    SleepyToy t;
    t.now += time;
    t.press(5);
    assertPlaying(1, 0, t);
    checkFadeStartsIn(WAIT_MS, t);
  }
  SleepyToy t;
  t.now += WAIT_MS - 1;  // just in time
  t.press(5);
  assertPlaying(1, 1, t);
}

void test_put_off_press_counts_if_it_is_accepted_before_the_fade() {
  for (bool inTime : {true, false}) {
    SleepyToy t;
    t.wait(WAIT_MS - Toy::DEBOUNCE_MS - 10);
    t.press(5);
    t.wait(WAIT_MS - Toy::DEBOUNCE_MS - (inTime ? 1 : 0));
    t.release(5);
    t.press(5);  // accepted once the Key has settled
    t.wait(1000);
    assertLit(t);
    assertPlaying(1, inTime ? 2 : 1, t);
  }
}

void test_no_press_counts_until_all_keys_are_released() {
  SleepyToy t;
  t.press(0);  // stays down while the toy sleeps
  t.wait(WAIT_MS + FADE_MS);
  t.press(5);
  t.press(6);
  t.settle();
  t.release(5);
  t.release(6);
  t.settle();
  t.press(5);  // while the first Key is still down
  t.settle();
  assertPlaying(1, 1, t);
  t.release(0);
  t.settle();
  t.press(6);
  assertPlaying(1, 1, t);
  t.settle();
  t.release(5);
  t.release(6);
  t.settle();
  t.press(6);
  assertPlaying(1, 2, t);
}

void test_keys_released_during_sleep_need_no_further_release() {
  SleepyToy t;
  t.press(0);
  t.wait(WAIT_MS + FADE_MS);
  t.release(0);
  t.wait(1000);
  t.press(5);
  t.settle();
  t.release(5);
  t.press(6);
  assertPlaying(1, 2, t);
}

void test_presses_without_effect_after_waking_restart_the_wait() {
  SleepyToy t;
  t.press(0);
  t.wait(WAIT_MS + FADE_MS);
  t.press(5);
  t.wait(1000);
  t.press(6);
  checkFadeStartsIn(WAIT_MS, t);
  t.wait(FADE_MS);
  t.press(7);
  assertPlaying(1, 1, t);  // after falling asleep without all released
}

void test_releasing_a_key_does_not_wake_the_toy() {
  SleepyToy t;
  t.press(5);
  t.press(6);
  t.wait(WAIT_MS + FADE_MS / 2);
  const float level = t.toy.brightness();
  t.release(5);
  t.wait(0);
  TEST_ASSERT_EQUAL_FLOAT(level, t.toy.brightness());
  t.wait(FADE_MS);
  // Its contact bounces.
  t.release(6);
  t.wait(2);
  t.press(6);
  t.wait(2);
  t.release(6);
  assertAsleep(t);
  t.wait(1000);
  assertAsleep(t);
}

void test_clock_may_stop_once_the_toy_is_asleep() {
  SleepyToy t;
  t.wait(WAIT_MS);
  TEST_ASSERT_FALSE(t.toy.canStandStill());
  t.wait(FADE_MS - 1);
  TEST_ASSERT_FALSE(t.toy.canStandStill());
  t.wait(1);
  TEST_ASSERT_TRUE(t.toy.canStandStill());
  t.press(5);
  TEST_ASSERT_FALSE(t.toy.canStandStill());
}

void test_clock_goes_on_until_a_key_released_during_sleep_has_settled() {
  SleepyToy t;
  t.press(5);
  t.wait(WAIT_MS + FADE_MS);
  TEST_ASSERT_TRUE(t.toy.canStandStill());
  t.release(5);
  t.wait(Toy::DEBOUNCE_MS - 1);
  t.press(5);  // put off, so it needs the clock to wake the toy
  t.wait(0);
  TEST_ASSERT_FALSE(t.toy.canStandStill());
  t.release(5);
  t.wait(1);
  TEST_ASSERT_TRUE(t.toy.canStandStill());
  // The clock stands still until the next press, which wakes the toy at once.
  t.press(5);
  assertLit(t);
}

void test_contacts_that_bounce_while_the_toy_is_woken_press_nothing() {
  for (uint32_t heldFor : {0u, 5u, 29u, 30u, 200u}) {
    SleepyToy t;
    t.wait(WAIT_MS + FADE_MS);
    t.press(5);
    t.wait(2);
    t.release(5);
    t.wait(2);
    t.press(5);
    t.wait(heldFor);
    t.release(5);
    t.wait(2);
    t.press(5);
    t.wait(2);
    t.release(5);
    t.wait(1000);
    assertPlaying(1, 0, t);
    t.press(5);
    assertPlaying(1, 1, t);
  }
}

void test_press_that_is_put_off_while_others_are_held_does_not_count() {
  SleepyToy t;
  t.wait(WAIT_MS + FADE_MS);
  t.press(5);
  t.press(6);
  t.settle();
  t.release(6);
  t.wait(2);
  t.press(6);  // put off, and the last other Key is released meanwhile
  t.wait(2);
  t.release(5);
  t.wait(1000);
  assertPlaying(1, 0, t);
  t.release(6);
  t.settle();
  t.press(6);
  assertPlaying(1, 1, t);
}

void test_waking_with_all_corners_does_not_open_the_menu() {
  SleepyToy t;
  t.press(0);
  t.wait(WAIT_MS + FADE_MS);
  for (uint8_t corner : {3, 12, 15}) t.press(corner);
  t.wait(1000);
  assertPlaying(1, 1, t);
  t.releaseCorners();
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
}

// The Picture stays lit for longer.
static const uint32_t PAINT_WAIT_MS = 10 * 60 * 1000;

static uint32_t waitOf(uint8_t mode) {
  return mode == PAINT ? PAINT_WAIT_MS : WAIT_MS;
}

// Starts with this Mode and Sleep turned on.
struct SleepyShippedToy : ShippedToy {
  explicit SleepyShippedToy(uint8_t mode, uint32_t startTime = 0)
      : ShippedToy(mode, 1, startTime) {
    toy.turnOnSleep();
  }
};

void test_every_shipped_mode_waits_for_its_own_time() {
  for (uint8_t mode = 1; mode <= ModeList::COUNT; mode++) {
    // From the start, and from a press, after which the clock wraps around.
    SleepyShippedToy t(mode, 0u - waitOf(mode) - 1000);
    checkFadeStartsIn(waitOf(mode), t);
    t.tap(5);
    checkFadeStartsIn(waitOf(mode), t);
    t.wait(FADE_MS - 2);
    TEST_ASSERT_FALSE(t.toy.isAsleep());
    t.wait(1);
    assertAsleep(t);
  }
}

void test_late_update_shows_what_is_due_in_paint() {
  SleepyShippedToy fading(PAINT);
  fading.wait(PAINT_WAIT_MS + FADE_MS - 1);
  TEST_ASSERT_LESS_THAN_FLOAT(0.1f, fading.toy.brightness());
  TEST_ASSERT_FALSE(fading.toy.isAsleep());
  SleepyShippedToy woken(PAINT);
  woken.now += PAINT_WAIT_MS;
  woken.press(5);
  TEST_ASSERT_TRUE(woken.isDark());  // so it did not paint
  SleepyShippedToy painted(PAINT);
  painted.now += PAINT_WAIT_MS - 1;
  painted.press(5);
  TEST_ASSERT_EQUAL_UINT8(5, painted.litKey());
}

void test_changing_the_mode_applies_the_time_of_the_new_one() {
  SleepyShippedToy t(PAINT);
  t.wait(PAINT_WAIT_MS - 1000);  // longer than the other Mode would wait
  t.switchTo(2);
  checkFadeStartsIn(WAIT_MS, t);
  t.tap(5);
  t.wait(WAIT_MS - 1000);
  t.switchTo(PAINT);
  checkFadeStartsIn(PAINT_WAIT_MS, t);
}

void test_mode_chosen_by_releasing_a_corner_applies_its_time() {
  SleepyShippedToy t(PAINT);
  t.openMenu();
  t.settle();
  const uint8_t key = t.menuKey(4);
  t.press(key);
  t.wait(1000);
  t.release(key);
  checkFadeStartsIn(WAIT_MS - 1000, t);  // from the press, as always
}

void test_menu_waits_as_long_as_the_mode_it_was_opened_from() {
  for (uint8_t mode : {static_cast<uint8_t>(2), PAINT}) {
    SleepyShippedToy t(mode);
    t.pressCorners();
    checkFadeStartsIn(waitOf(mode), t);
    TEST_ASSERT_TRUE(t.showsMenu());
  }
}

// Shows the time it is given, counted from its start.
class Clock : public Mode {
 public:
  void start(ModeContext &context) override {
    startedAt_ = context.now;
    draw(context);
  }
  void update(ModeContext &context) override { draw(context); }
  void keyPressed(uint8_t, ModeContext &context) override { draw(context); }

 private:
  void draw(ModeContext &context) {
    const uint32_t elapsed = context.now - startedAt_;
    context.frame.keys[0] = {static_cast<uint8_t>(elapsed >> 16),
                             static_cast<uint8_t>(elapsed >> 8),
                             static_cast<uint8_t>(elapsed)};
  }

  uint32_t startedAt_ = 0;
};

struct ClockToy : HandheldToy {
  Clock clock;

  explicit ClockToy(uint32_t startTime = 0) : HandheldToy(1, 0, startTime) {
    modes[0] = &clock;
    toy.start(now);
    toy.turnOnSleep();
  }
  uint32_t shownTime() const {
    return key(0).r << 16 | key(0).g << 8 | key(0).b;
  }
};

void test_time_stands_still_for_the_mode_from_the_fade_until_waking() {
  // The clock wraps around during the wait, during Sleep, or not at all.
  for (uint32_t startTime : {0u, 0u - WAIT_MS / 2, 0u - WAIT_MS - FADE_MS}) {
    for (uint32_t time : WAKING_TIMES) {
      ClockToy t(startTime);
      t.wait(WAIT_MS);
      TEST_ASSERT_EQUAL_UINT32(WAIT_MS, t.shownTime());
      t.wait((time - WAIT_MS) / 2);
      TEST_ASSERT_EQUAL_UINT32(WAIT_MS, t.shownTime());
      t.wait(time - WAIT_MS - (time - WAIT_MS) / 2);
      t.press(5);
      t.wait(0);
      TEST_ASSERT_EQUAL_UINT32(WAIT_MS, t.shownTime());
      t.wait(100);
      TEST_ASSERT_EQUAL_UINT32(WAIT_MS + 100, t.shownTime());
      t.release(5);
      t.now += 50;
      t.press(5);
      TEST_ASSERT_EQUAL_UINT32(WAIT_MS + 150, t.shownTime());
    }
  }
}

void test_time_stands_still_from_when_the_fade_was_due() {
  ClockToy updatedLate;
  updatedLate.wait(WAIT_MS + 700);
  TEST_ASSERT_EQUAL_UINT32(WAIT_MS, updatedLate.shownTime());
  updatedLate.press(5);
  updatedLate.wait(1);
  TEST_ASSERT_EQUAL_UINT32(WAIT_MS + 1, updatedLate.shownTime());

  ClockToy wokenFirst;
  wokenFirst.now += WAIT_MS + 700;
  wokenFirst.press(5);
  TEST_ASSERT_EQUAL_UINT32(WAIT_MS, wokenFirst.shownTime());
  wokenFirst.wait(1);
  TEST_ASSERT_EQUAL_UINT32(WAIT_MS + 1, wokenFirst.shownTime());
}

void test_time_stands_still_each_time_the_toy_sleeps() {
  ClockToy t;
  for (uint8_t times = 1; times <= 3; times++) {
    t.wait(WAIT_MS + 5000);
    TEST_ASSERT_EQUAL_UINT32(times * WAIT_MS, t.shownTime());
    t.tap(5);
  }
}

static void assertSameFrame(const Frame &expected, const HandheldToy &t) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    assertColor(expected.keys[key], t.key(key));
  }
}

void test_menu_stands_still_and_goes_on_after_waking() {
  SleepyToy t;
  const uint8_t modeKey = t.menuKey(2);
  const uint8_t brightnessKey = t.brightnessKey();
  t.pressCorners();
  t.wait(WAIT_MS);
  const Frame before = t.toy.frame();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(FADE_MS + 400);
  assertSameFrame(before, t);
  t.press(modeKey);  // would choose its Mode
  t.wait(0);
  assertSameFrame(before, t);
  t.releaseCorners();
  t.settle();
  t.press(brightnessKey);  // which does nothing, as the other Key is still down
  t.settle();
  assertLit(t);
  t.release(modeKey);
  t.release(brightnessKey);
  t.settle();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.press(modeKey);
  assertPlaying(2, 0, t);
}

// Goes to Sleep before the Menu closes.
class Sleepyhead : public StandIn {
 public:
  static const uint32_t WAIT_MS = 5000;
  uint32_t sleepWait() const override { return WAIT_MS; }
};

void test_brightness_screen_stands_still_and_goes_on_after_waking() {
  Sleepyhead mode;
  HandheldToy t(1, 0, 0u - 8000);  // the clock wraps around during Sleep
  t.modes[0] = &mode;
  t.toy.start(t.now, onlySaved(1, 2));
  t.toy.turnOnSleep();
  t.openMenu();
  t.chooseBrightness(3);
  t.wait(Sleepyhead::WAIT_MS);
  const Frame before = t.toy.frame();
  TEST_ASSERT_TRUE(t.showsBrightness());
  t.wait(FADE_MS);
  assertAsleep(t);
  t.wait(10 * WAIT_MS);
  assertSameFrame(before, t);

  const uint8_t waking[] = {0, 5, t.levelKey(2), t.levelKey(4)};
  for (uint8_t key : waking) t.press(key);
  t.wait(0);
  assertSameFrame(before, t);
  t.settle();
  for (uint8_t key : waking) t.release(key);
  TEST_ASSERT_TRUE(t.showsBrightness());  // as waking the toy does nothing else
  assertLit(t, 3);
  Settings toSave;
  TEST_ASSERT_FALSE(t.toy.takeSaveRequest(toSave));  // the Menu is still open

  // Only what was left of the ten seconds goes by.
  t.wait(3000);
  t.press(0);  // keeps the toy awake, and only leads back when released
  t.wait(Toy::MENU_TIMEOUT_MS - Sleepyhead::WAIT_MS - Toy::DEBOUNCE_MS - 3000 -
         1);
  TEST_ASSERT_TRUE(t.showsBrightness());
  t.wait(1);
  assertColor({0, 0, 77}, t.key(0));  // the Mode
  assertLit(t, 3);
  TEST_ASSERT_TRUE(t.toy.takeSaveRequest(toSave));
  TEST_ASSERT_EQUAL_UINT8(3, toSave.brightness);
}

// However long the player tries levels, the Menu closes before the toy sleeps.
void test_corner_held_on_the_brightness_screen_into_sleep_does_nothing() {
  for (uint32_t releasedAfter : {WAIT_MS, WAIT_MS + FADE_MS, 10 * WAIT_MS}) {
    for (bool isUpdated : {true, false}) {
      for (bool goesBack : {true, false}) {
        SleepyToy t(0u - 3 * WAIT_MS, 2);
        t.openMenu();
        for (uint8_t i = 0; i < 50; i++) {
          t.chooseBrightness(i % FULL + 1);
          t.wait(9000);
          if (i % 3 == 0) t.returnToMenu();
        }
        t.chooseBrightness(3);
        for (uint8_t corner : {0, 12, 15}) t.press(corner);
        // Each release gives the Menu another ten seconds.
        t.wait(Toy::MENU_TIMEOUT_MS - 1);
        t.release(15);
        assertLit(t, 4);
        t.wait(Toy::MENU_TIMEOUT_MS - 1);
        if (goesBack) {
          t.release(0);
          TEST_ASSERT_TRUE(t.showsMenu());
        }
        const uint32_t rest = releasedAfter - 2 * (Toy::MENU_TIMEOUT_MS - 1);
        if (isUpdated) {
          t.wait(rest);
        } else {
          t.now += rest;
        }
        t.release(12);
        t.release(0);
        t.wait(FADE_MS);
        assertAsleep(t);
        assertPlaying(1, 0, t);
        t.press(5);
        assertLit(t, 4);
        Settings toSave;
        TEST_ASSERT_TRUE(t.toy.takeSaveRequest(toSave));
        TEST_ASSERT_EQUAL_UINT8(4, toSave.brightness);
      }
    }
  }
}

void test_menu_closes_in_time_if_its_corners_are_released_during_sleep() {
  SleepyToy t;
  t.pressCorners();
  t.wait(WAIT_MS + FADE_MS);
  t.releaseCorners();
  t.wait(5 * Toy::MENU_TIMEOUT_MS);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.press(0);  // a corner, which would choose at release
  t.settle();
  t.release(0);
  t.wait(Toy::MENU_TIMEOUT_MS - Toy::DEBOUNCE_MS - 1);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(1);
  assertPlaying(1, 0, t);  // started again, as always after the Menu
}

// Two toys of the same Mode and seed in the same hands, of which only one goes
// to Sleep. Their times differ once it has.
struct TwinToys {
  ShippedToy sleepy;
  ShippedToy awake;
  RandomSource random;

  TwinToys(uint8_t mode, uint32_t seed, uint32_t startTime)
      : sleepy(mode, seed, startTime),
        awake(mode, seed, startTime),
        random(seed) {
    sleepy.toy.turnOnSleep();
  }
  void wait(uint32_t duration) {
    sleepy.wait(duration);
    awake.wait(duration);
  }
  void check() {
    assertSameFrame(awake.toy.frame(), sleepy);
    assertLit(sleepy);
  }
  void playAtRandom(uint16_t presses) {
    for (uint16_t i = 0; i < presses; i++) {
      const uint8_t key = random.below(KEY_COUNT);
      sleepy.tap(key);
      awake.tap(key);
      check();
      const uint32_t pause = 2 * Toy::DEBOUNCE_MS + random.below(1500);
      for (uint32_t elapsed = 0; elapsed < pause; elapsed += 5) {
        wait(5);
        check();
      }
    }
  }
};

void test_every_shipped_mode_goes_on_as_without_sleep() {
  static const uint32_t STEP_MS = 10;
  for (uint8_t mode = 1; mode <= ModeList::COUNT; mode++) {
    for (uint32_t seed = 1; seed <= 4; seed++) {
      const uint32_t sleepTime = WAKING_TIMES[seed - 1] - WAIT_MS;
      const bool isUpdatedLate = seed % 2 == 0;
      TwinToys pair(mode, seed, 0u - seed * waitOf(mode) / 2);
      pair.playAtRandom(30);
      const uint8_t lastKey = pair.random.below(KEY_COUNT);
      pair.sleepy.press(lastKey);
      pair.awake.press(lastKey);
      for (uint32_t elapsed = STEP_MS; elapsed < waitOf(mode);
           elapsed += STEP_MS) {
        pair.wait(STEP_MS);
        pair.check();
      }
      pair.awake.wait(STEP_MS);
      if (isUpdatedLate) {
        pair.sleepy.wait(STEP_MS + sleepTime);
      } else {
        pair.sleepy.wait(STEP_MS);
        pair.sleepy.wait(sleepTime);
      }
      assertSameFrame(pair.awake.toy.frame(), pair.sleepy);

      pair.sleepy.press(otherKey(lastKey));
      pair.check();
      pair.sleepy.release(lastKey);
      pair.sleepy.release(otherKey(lastKey));
      pair.awake.release(lastKey);
      for (uint32_t elapsed = 0; elapsed < 3000; elapsed += STEP_MS) {
        pair.wait(STEP_MS);
        pair.check();
      }
      pair.playAtRandom(30);
    }
  }
}

void test_choices_are_still_saved_during_sleep() {
  SleepyToy t;
  t.openMenu();
  t.chooseBrightness(2);
  t.choose(2);
  t.wait(WAIT_MS + FADE_MS);
  assertAsleep(t);
  Settings toSave;
  TEST_ASSERT_TRUE(t.toy.takeSaveRequest(toSave));
  TEST_ASSERT_EQUAL_UINT8(2, toSave.mode);
  TEST_ASSERT_EQUAL_UINT8(2, toSave.brightness);
  TEST_ASSERT_FALSE(t.toy.takeSaveRequest(toSave));
}

// Ends a Run by itself just before the toy goes to Sleep, so that its score
// screen is only due after waking.
class LateScore : public Mode {
 public:
  static const uint8_t SCORE = 7;

  void start(ModeContext &context) override { startedAt_ = context.now; }
  void update(ModeContext &context) override {
    if (reported_ || context.now - startedAt_ < WAIT_MS - 1) return;
    context.bestScore.report(SCORE, context.now, 1000);
    reported_ = true;
  }
  void keyPressed(uint8_t, ModeContext &) override {}
  uint8_t highestPossibleScore() const override { return SCORE; }

 private:
  uint32_t startedAt_ = 0;
  bool reported_ = false;
};

void test_best_score_is_saved_once_asleep_if_its_screen_is_not_due_yet() {
  LateScore mode;
  Mode *modes[] = {&mode};
  Toy toy(modes, 1, 0);
  toy.start(0);
  toy.turnOnSleep();
  Settings toSave;
  toy.update(WAIT_MS - 1);
  toy.update(WAIT_MS + FADE_MS - 1);
  TEST_ASSERT_FALSE(toy.takeSaveRequest(toSave));  // would interrupt the fade
  toy.update(WAIT_MS + FADE_MS);
  TEST_ASSERT_TRUE(toy.isAsleep());
  TEST_ASSERT_FALSE(toy.canStandStill());
  TEST_ASSERT_TRUE(toy.takeSaveRequest(toSave));
  TEST_ASSERT_TRUE(toy.canStandStill());
  TEST_ASSERT_EQUAL_UINT8(LateScore::SCORE, toSave.bestScores[0]);
  toy.keyPressed(5, 2 * WAIT_MS);
  toy.update(2 * WAIT_MS + 1000);
  TEST_ASSERT_FALSE(toy.takeSaveRequest(toSave));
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
  RUN_TEST(test_waking_press_brings_the_lights_back_at_once_and_does_not_count);
  RUN_TEST(test_waking_press_restarts_the_wait);
  RUN_TEST(test_press_that_comes_before_a_late_update_only_wakes_the_toy);
  RUN_TEST(test_put_off_press_counts_if_it_is_accepted_before_the_fade);
  RUN_TEST(test_no_press_counts_until_all_keys_are_released);
  RUN_TEST(test_keys_released_during_sleep_need_no_further_release);
  RUN_TEST(test_presses_without_effect_after_waking_restart_the_wait);
  RUN_TEST(test_releasing_a_key_does_not_wake_the_toy);
  RUN_TEST(test_clock_may_stop_once_the_toy_is_asleep);
  RUN_TEST(test_clock_goes_on_until_a_key_released_during_sleep_has_settled);
  RUN_TEST(test_contacts_that_bounce_while_the_toy_is_woken_press_nothing);
  RUN_TEST(test_press_that_is_put_off_while_others_are_held_does_not_count);
  RUN_TEST(test_waking_with_all_corners_does_not_open_the_menu);
  RUN_TEST(test_every_shipped_mode_waits_for_its_own_time);
  RUN_TEST(test_late_update_shows_what_is_due_in_paint);
  RUN_TEST(test_changing_the_mode_applies_the_time_of_the_new_one);
  RUN_TEST(test_mode_chosen_by_releasing_a_corner_applies_its_time);
  RUN_TEST(test_menu_waits_as_long_as_the_mode_it_was_opened_from);
  RUN_TEST(test_time_stands_still_for_the_mode_from_the_fade_until_waking);
  RUN_TEST(test_time_stands_still_from_when_the_fade_was_due);
  RUN_TEST(test_time_stands_still_each_time_the_toy_sleeps);
  RUN_TEST(test_menu_stands_still_and_goes_on_after_waking);
  RUN_TEST(test_brightness_screen_stands_still_and_goes_on_after_waking);
  RUN_TEST(test_corner_held_on_the_brightness_screen_into_sleep_does_nothing);
  RUN_TEST(test_menu_closes_in_time_if_its_corners_are_released_during_sleep);
  RUN_TEST(test_every_shipped_mode_goes_on_as_without_sleep);
  RUN_TEST(test_choices_are_still_saved_during_sleep);
  RUN_TEST(test_best_score_is_saved_once_asleep_if_its_screen_is_not_due_yet);
  return UNITY_END();
}
