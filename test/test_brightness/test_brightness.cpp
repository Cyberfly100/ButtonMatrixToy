#include <initializer_list>

#include "../HandheldToy.h"

void setUp() {}
void tearDown() {}

static const float LEVELS[] = {0.1f, 0.25f, 0.5f, 1.0f};

static void assertLevel(uint8_t level, const StandInToy &t) {
  TEST_ASSERT_EQUAL_FLOAT(LEVELS[level - 1], t.toy.brightness());
}

static uint8_t whiteOf(const StandInToy &t, uint8_t key) {
  const Color color = t.toy.frame().keys[key];
  TEST_ASSERT_TRUE_MESSAGE(color.r == color.g && color.r == color.b, "white");
  return color.r;
}

// Checks that the Key of this level breathes, having been chosen or first shown
// right now, and that the others are steady and get brighter to the right.
static void checkBottomRow(StandInToy &t, uint8_t level) {
  const uint8_t current = 12 + level - 1;
  uint8_t steady[KEY_COUNT];
  uint8_t previous = 0;
  for (uint8_t key = 12; key < 16; key++) steady[key] = whiteOf(t, key);
  for (uint8_t key = 12; key < 16; key++) {
    if (key == current) continue;
    TEST_ASSERT_GREATER_THAN_UINT8(previous, steady[key]);
    TEST_ASSERT_GREATER_THAN_UINT8(steady[key], steady[current]);
    previous = steady[key];
  }
  for (uint16_t elapsed = 1; elapsed <= 1500; elapsed++) {
    t.wait(1);
    for (uint8_t key = 12; key < 16; key++) {
      const uint8_t white = whiteOf(t, key);
      if (key != current) TEST_ASSERT_EQUAL_UINT8(steady[key], white);
      TEST_ASSERT_GREATER_THAN_UINT8(0, white);
    }
    if (elapsed == 750) {
      TEST_ASSERT_LESS_THAN_UINT8(steady[current] / 5, whiteOf(t, current));
    }
  }
  TEST_ASSERT_EQUAL_UINT8(steady[current], whiteOf(t, current));
}

void test_toy_starts_at_the_saved_level() {
  for (uint8_t level = 1; level <= 4; level++) {
    assertLevel(level, StandInToy(2, 0, 1, level));
  }
}

void test_toy_starts_at_full_brightness_without_a_valid_level() {
  for (uint8_t invalid : {0, 5, 255}) {
    assertLevel(4, StandInToy(2, 0, 1, invalid));
  }
}

void test_bottom_row_of_the_menu_shows_the_levels() {
  for (uint8_t level = 1; level <= 4; level++) {
    StandInToy t(2, 0xFFFFFE00u, 1, level);  // the clock wraps meanwhile
    t.pressCorners();
    checkBottomRow(t, level);
  }
}

void test_choosing_a_level_applies_at_once_and_keeps_the_menu_open() {
  StandInToy t(2);
  t.openMenu();
  t.settle();
  for (uint8_t level : {2, 3}) {  // on press
    t.press(12 + level - 1);
    assertLevel(level, t);
    checkBottomRow(t, level);
    t.release(12 + level - 1);
    TEST_ASSERT_TRUE(t.toy.frame().keys[0] != OFF);
  }
  for (uint8_t level : {1, 4}) {  // corners, on release
    const float before = t.toy.brightness();
    t.press(12 + level - 1);
    t.settle();
    TEST_ASSERT_EQUAL_FLOAT(before, t.toy.brightness());
    t.release(12 + level - 1);
    assertLevel(level, t);
    checkBottomRow(t, level);
  }
  t.press(1);
  assertPlaying(2, 0, t);
  assertLevel(4, t);
}

void test_opening_and_cancelling_the_menu_keep_the_level() {
  StandInToy t(2, 0, 1, 3);
  t.openMenu();
  assertLevel(3, t);
  t.settle();
  t.pressCorners();
  assertPlaying(1, 0, t);
  t.settle();
  t.releaseCorners();
  t.settle();
  assertLevel(3, t);
}

void test_level_stays_after_the_menu_is_cancelled_or_times_out() {
  StandInToy t(2);
  t.openMenu();
  t.tap(13);
  t.settle();
  t.settle();
  t.pressCorners();
  assertPlaying(1, 0, t);
  assertLevel(2, t);
  t.settle();
  t.releaseCorners();
  t.openMenu();
  t.tap(14);
  t.wait(10000);
  assertPlaying(1, 0, t);
  assertLevel(3, t);
}

void test_choosing_a_level_restarts_the_timeout() {
  StandInToy t(2);
  t.openMenu();
  t.wait(9000);
  t.press(13);
  t.wait(9999);
  TEST_ASSERT_TRUE(t.toy.frame().keys[13] != t.toy.frame().keys[14]);
  TEST_ASSERT_TRUE(t.toy.frame().keys[2] == OFF);
  t.wait(1);
  assertPlaying(1, 0, t);
}

void test_bottom_row_does_not_set_the_level_in_a_mode() {
  StandInToy t(2);
  for (uint8_t key = 12; key < 16; key++) {
    t.tap(key);
    t.settle();
    assertLevel(4, t);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_toy_starts_at_the_saved_level);
  RUN_TEST(test_toy_starts_at_full_brightness_without_a_valid_level);
  RUN_TEST(test_bottom_row_of_the_menu_shows_the_levels);
  RUN_TEST(test_choosing_a_level_applies_at_once_and_keeps_the_menu_open);
  RUN_TEST(test_opening_and_cancelling_the_menu_keep_the_level);
  RUN_TEST(test_level_stays_after_the_menu_is_cancelled_or_times_out);
  RUN_TEST(test_choosing_a_level_restarts_the_timeout);
  RUN_TEST(test_bottom_row_does_not_set_the_level_in_a_mode);
  return UNITY_END();
}
