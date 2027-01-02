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

// The Keys above the levels: once around the rainbow from red, and the same
// amount of light from each.
static const Color PREVIEW[12] = {
    {255, 0, 0}, {192, 63, 0},  {129, 126, 0}, {66, 189, 0},
    {0, 255, 0}, {0, 192, 63},  {0, 129, 126}, {0, 66, 189},
    {0, 0, 255}, {63, 0, 192},  {126, 0, 129}, {189, 0, 66},
};

static void assertScreen(const StandInToy &t) {
  for (uint8_t key = 0; key < 12; key++) assertColor(PREVIEW[key], t.key(key));
  for (uint8_t key = 12; key < 16; key++) {
    TEST_ASSERT_NOT_EQUAL_MESSAGE(0, whiteOf(t, key), "level lit");
  }
}

// Checks that the Brightness screen is shown, and that the Key of this level
// breathes, having been chosen or first shown right now, while the others are
// steady and get brighter to the right, and the rainbow stands still.
static void checkScreen(StandInToy &t, uint8_t level) {
  const uint8_t current = 12 + level - 1;
  uint8_t steady[KEY_COUNT];
  uint8_t previous = 0;
  assertScreen(t);
  for (uint8_t key = 12; key < 16; key++) steady[key] = whiteOf(t, key);
  for (uint8_t key = 12; key < 16; key++) {
    if (key == current) continue;
    TEST_ASSERT_GREATER_THAN_UINT8(previous, steady[key]);
    TEST_ASSERT_GREATER_THAN_UINT8(steady[key], steady[current]);
    previous = steady[key];
  }
  for (uint16_t elapsed = 1; elapsed <= 1500; elapsed++) {
    t.wait(1);
    assertScreen(t);
    for (uint8_t key = 12; key < 16; key++) {
      const uint8_t white = whiteOf(t, key);
      if (key != current) TEST_ASSERT_EQUAL_UINT8(steady[key], white);
    }
    if (elapsed == 750) {
      TEST_ASSERT_LESS_THAN_UINT8(steady[current] / 5, whiteOf(t, current));
    }
  }
  TEST_ASSERT_EQUAL_UINT8(steady[current], whiteOf(t, current));
}

// A toy with two stand-in Modes that shows the Brightness screen.
struct BrightnessToy : StandInToy {
  explicit BrightnessToy(uint8_t level = Toy::NO_BRIGHTNESS,
                         uint32_t startTime = 0)
      : StandInToy(2, startTime, 1, level) {
    openMenu();
    openBrightness();
    assertScreen(*this);
  }
};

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

void test_releasing_the_last_key_of_the_menu_shows_the_levels() {
  for (uint8_t level = 1; level <= 4; level++) {
    StandInToy t(2, 0xFFFFFE00u, 1, level);  // the clock wraps meanwhile
    t.openMenu();
    t.wait(200);
    t.press(15);
    t.wait(300);
    TEST_ASSERT_TRUE(t.showsMenu());
    t.release(15);
    assertLevel(level, t);  // as that release chooses none
    checkScreen(t, level);
    assertLevel(level, t);
  }
}

void test_choosing_a_level_applies_at_once_and_keeps_the_screen_open() {
  BrightnessToy t;
  t.settle();
  for (uint8_t level : {2, 3}) {  // on press
    t.press(12 + level - 1);
    assertLevel(level, t);
    checkScreen(t, level);
    t.release(12 + level - 1);
    assertScreen(t);
  }
  for (uint8_t level : {1, 4}) {  // corners, on release
    const float before = t.toy.brightness();
    t.press(12 + level - 1);
    t.settle();
    TEST_ASSERT_EQUAL_FLOAT(before, t.toy.brightness());
    t.release(12 + level - 1);
    assertLevel(level, t);
    checkScreen(t, level);
  }
}

void test_current_level_can_be_chosen_again() {
  BrightnessToy t(2);
  t.wait(500);
  t.press(13);
  assertLevel(2, t);
  checkScreen(t, 2);
}

static void assertSameFrame(const Frame &expected, const StandInToy &t) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    assertColor(expected.keys[key], t.key(key));
  }
}

void test_rainbow_draws_no_more_current_than_the_whole_grid_in_colors() {
  uint32_t limit = 0;
  for (const Color &color : GRADIENT) limit += color.r + color.g + color.b;
  for (uint8_t level = 1; level <= 4; level++) {
    BrightnessToy t(level);  // the current level is at its brightest
    uint32_t sum = 0;
    for (const Color &color : t.toy.frame().keys) {
      sum += color.r + color.g + color.b;
    }
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(limit, sum);
  }
}

void test_each_key_of_the_rainbow_leads_back_to_the_menu() {
  for (uint8_t modeCount : {2, 12, 15}) {
    for (uint8_t key = 0; key < 12; key++) {
      StandInToy t(modeCount, 0xFFFFE000u, 1, 3);  // wraps around after 8192 ms
      t.openMenu();
      const Frame menu = t.toy.frame();
      t.openBrightness();
      t.wait(9000);
      t.press(key);
      uint32_t elapsed = 0;  // since it led back
      if (key == 0 || key == 3) {  // corners, on release
        t.wait(500);
        assertScreen(t);
        t.release(key);
        assertSameFrame(menu, t);
      } else {
        assertSameFrame(menu, t);  // on press
        t.wait(500);
        t.release(key);
        elapsed = 500;
      }
      t.wait(9999 - elapsed);
      assertSameFrame(menu, t);  // as neither chooses a Mode
      assertLevel(3, t);
      t.wait(1);
      assertPlaying(1, 0, t);
      assertLevel(3, t);
    }
  }
}

void test_corners_in_any_order_lead_back_to_the_mode_and_keep_the_level() {
  uint8_t orders = 0;
  for (uint8_t a : CORNERS) {
    for (uint8_t b : CORNERS) {
      for (uint8_t c : CORNERS) {
        if (a == b || b == c || a == c) continue;
        const uint8_t d = 0 + 3 + 12 + 15 - a - b - c;
        orders++;
        StandInToy t(2);
        t.press(5);  // which starting afresh makes it forget
        t.openMenu();
        t.chooseBrightness(2);
        t.settle();
        t.settle();
        for (uint8_t corner : {a, b, c}) {
          t.press(corner);
          t.settle();
          assertScreen(t);
        }
        t.press(d);
        assertPlaying(1, 0, t);
        t.settle();
        for (uint8_t corner : {a, b, c, d}) {
          t.release(corner);
          t.wait(10);
        }
        t.settle();
        assertPlaying(1, 0, t);
        assertLevel(2, t);
      }
    }
  }
  TEST_ASSERT_EQUAL_UINT8(24, orders);
}

void test_time_leads_back_to_the_mode_and_keeps_the_level() {
  StandInToy t(2, 0xFFFFF000u);  // wraps around after 4096 ms
  t.press(5);
  t.openMenu();
  t.wait(9000);
  t.openBrightness();  // which starts the ten seconds again
  t.wait(9999);
  assertScreen(t);
  t.wait(1);
  assertPlaying(1, 0, t);
  assertLevel(4, t);

  t.openMenu();
  t.openBrightness();
  for (uint8_t level : {3, 1, 4, 2}) {  // each starts them once more
    t.wait(9000);
    t.chooseBrightness(level);
  }
  t.wait(9999);
  assertScreen(t);
  t.wait(1);
  assertPlaying(1, 0, t);
  assertLevel(2, t);
}

void test_going_back_and_forth_starts_the_ten_seconds_again() {
  BrightnessToy t;
  for (uint8_t i = 0; i < 3; i++) {
    t.wait(9000);
    t.returnToMenu();
    t.wait(9000);
    TEST_ASSERT_TRUE(t.showsMenu());
    t.openBrightness();
    assertScreen(t);
  }
  checkScreen(t, 4);
  t.wait(9999 - 1500);  // as that check takes a whole breath
  assertScreen(t);
  t.wait(1);
  assertPlaying(1, 0, t);
}

void test_corners_lead_to_the_mode_if_one_was_held_since_the_screen() {
  for (uint8_t held : CORNERS) {
    StandInToy t(12);
    t.press(5);  // which starting afresh makes it forget
    t.openMenu();
    t.openBrightness();
    t.settle();
    t.press(held);
    t.press(6);  // leads back
    TEST_ASSERT_TRUE(t.showsMenu());
    for (uint8_t corner : CORNERS) {
      if (corner == held) continue;
      TEST_ASSERT_TRUE(t.showsMenu());
      t.press(corner);
    }
    assertPlaying(1, 0, t);
  }
}

void test_corner_held_through_the_timeout_does_nothing() {
  for (uint8_t corner : CORNERS) {
    BrightnessToy t(2);
    t.wait(9900);
    t.press(corner);
    t.wait(99);
    assertScreen(t);
    t.wait(1);
    assertPlaying(1, 0, t);
    t.release(corner);
    assertPlaying(1, 0, t);
    assertLevel(2, t);
  }
}

void test_key_events_after_the_timeout_go_to_the_mode() {
  for (uint8_t key : {5, 14}) {
    BrightnessToy t(2);
    t.now += 10000;  // the Key event arrives before the next update
    t.press(key);
    assertPlaying(1, 1, t);
    assertLevel(2, t);
  }
  for (uint8_t corner : CORNERS) {
    BrightnessToy t(2);
    t.settle();
    t.press(corner);
    t.now += 10000;
    t.release(corner);
    assertPlaying(1, 0, t);
    assertLevel(2, t);
  }
}

void test_corners_held_since_the_menu_do_nothing() {
  StandInToy t(2, 0, 1, 3);
  t.openMenu();
  t.settle();
  for (uint8_t corner : {0, 12, 15}) t.press(corner);
  t.settle();
  t.release(15);  // opens the screen
  assertScreen(t);
  t.settle();
  t.release(12);
  assertLevel(3, t);
  t.settle();
  for (uint8_t corner : {3, 12, 15}) t.press(corner);
  assertPlaying(1, 0, t);  // as the first one is still held
  assertLevel(3, t);

  BrightnessToy other(3);
  other.returnToMenu();
  other.settle();
  for (uint8_t corner : {0, 3, 15}) other.press(corner);
  other.settle();
  for (uint8_t corner : {15, 0, 3}) {
    other.release(corner);
    assertScreen(other);
  }
}

void test_corners_held_since_the_screen_choose_nothing_in_the_menu() {
  for (uint8_t back : {0, 3, 6}) {  // on release, or press for the last one
    StandInToy t(12, 0, 1, 3);
    t.openMenu();
    t.openBrightness();
    t.settle();
    for (uint8_t corner : {0, 3, 15}) t.press(corner);
    t.settle();
    if (isCorner(back)) {
      t.release(back);
    } else {
      t.press(back);
    }
    TEST_ASSERT_TRUE(t.showsMenu());
    t.settle();
    t.release(6);
    for (uint8_t corner : {0, 3, 15}) {
      t.release(corner);
      t.settle();
      TEST_ASSERT_TRUE(t.showsMenu());
    }
    assertLevel(3, t);
    t.press(back);  // now on purpose
    t.settle();
    t.release(back);
    assertPlaying(back + 1, 0, t);
  }
}

void test_bouncing_keys_choose_nothing_by_accident() {
  StandInToy t(12, 0, 1, 2);
  const auto bounce = [&t](uint8_t key) {
    t.press(key);
    t.wait(2);
    t.release(key);
    t.wait(2);
    t.press(key);
    t.wait(500);
    t.release(key);
    t.wait(2);
    t.press(key);
    t.wait(2);
    t.release(key);
  };
  t.openMenu();
  t.settle();
  bounce(15);
  t.wait(1000);
  assertScreen(t);
  assertLevel(2, t);

  bounce(15);  // now on purpose
  assertLevel(4, t);
  t.wait(1000);
  assertScreen(t);

  for (uint8_t key : {0, 6}) {
    bounce(key);
    t.wait(1000);
    TEST_ASSERT_TRUE(t.showsMenu());
    t.openBrightness();
  }
}

void test_menu_shows_the_modes_again_after_the_screen() {
  BrightnessToy t;
  t.settle();
  t.pressCorners();
  t.settle();
  t.releaseCorners();
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.press(1);
  assertPlaying(2, 0, t);
}

void test_keys_beside_the_last_one_do_not_set_the_level_in_the_menu() {
  StandInToy t(2, 0, 1, 4);
  t.openMenu();
  t.settle();
  for (uint8_t key : {12, 13, 14}) {
    t.press(key);
    t.settle();
    t.release(key);
    TEST_ASSERT_TRUE(t.showsMenu());
    assertLevel(4, t);
  }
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
  RUN_TEST(test_releasing_the_last_key_of_the_menu_shows_the_levels);
  RUN_TEST(test_choosing_a_level_applies_at_once_and_keeps_the_screen_open);
  RUN_TEST(test_current_level_can_be_chosen_again);
  RUN_TEST(test_rainbow_draws_no_more_current_than_the_whole_grid_in_colors);
  RUN_TEST(test_each_key_of_the_rainbow_leads_back_to_the_menu);
  RUN_TEST(test_corners_in_any_order_lead_back_to_the_mode_and_keep_the_level);
  RUN_TEST(test_time_leads_back_to_the_mode_and_keeps_the_level);
  RUN_TEST(test_going_back_and_forth_starts_the_ten_seconds_again);
  RUN_TEST(test_corners_lead_to_the_mode_if_one_was_held_since_the_screen);
  RUN_TEST(test_corner_held_through_the_timeout_does_nothing);
  RUN_TEST(test_key_events_after_the_timeout_go_to_the_mode);
  RUN_TEST(test_corners_held_since_the_menu_do_nothing);
  RUN_TEST(test_corners_held_since_the_screen_choose_nothing_in_the_menu);
  RUN_TEST(test_bouncing_keys_choose_nothing_by_accident);
  RUN_TEST(test_menu_shows_the_modes_again_after_the_screen);
  RUN_TEST(test_keys_beside_the_last_one_do_not_set_the_level_in_the_menu);
  RUN_TEST(test_opening_and_cancelling_the_menu_keep_the_level);
  RUN_TEST(test_bottom_row_does_not_set_the_level_in_a_mode);
  return UNITY_END();
}
