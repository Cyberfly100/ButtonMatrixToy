#include "../HandheldToy.h"

void setUp() {}
void tearDown() {}

static void assertMenu(uint8_t modeCount, const StandInToy &t) {
  const Frame &frame = t.toy.frame();
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    // The last one is for the Brightness.
    TEST_ASSERT_EQUAL_MESSAGE(i < modeCount || i == 15, frame.keys[i] != OFF,
                              "Key lit");
    for (uint8_t j = 0; j < i && frame.keys[i] != OFF; j++) {
      TEST_ASSERT_TRUE_MESSAGE(frame.keys[i] != frame.keys[j], "same color");
    }
  }
}

void test_menu_opens_once_all_corners_are_down_together() {
  StandInToy t(2);
  for (uint8_t i = 0; i < 3; i++) {
    t.press(CORNERS[i]);
    t.wait(700);
    assertPlaying(1, i + 1, t);
  }
  t.press(CORNERS[3]);
  assertMenu(2, t);
  t.wait(10);
  assertMenu(2, t);
}

void test_corners_pressed_one_after_another_do_not_open_the_menu() {
  StandInToy t(2);
  for (uint8_t corner : CORNERS) {
    t.press(corner);
    t.settle();
    t.release(corner);
  }
  assertPlaying(1, 4, t);
}

void test_menu_lights_one_key_per_mode_in_distinct_colors() {
  for (uint8_t count = 1; count <= 15; count++) {
    StandInToy t(count);
    t.openMenu();
    assertMenu(count, t);
  }
}

void test_last_key_of_the_menu_is_white_and_nothing_moves() {
  StandInToy t(12);
  t.pressCorners();
  const Frame opened = t.toy.frame();
  const Color last = opened.keys[15];
  TEST_ASSERT_TRUE(last.r == last.g && last.r == last.b);
  // At least half as much light as from a Mode, so that it is easy to find.
  const Color mode = opened.keys[0];
  TEST_ASSERT_GREATER_OR_EQUAL_UINT16((mode.r + mode.g + mode.b) / 2,
                                      last.r + last.g + last.b);
  for (uint16_t elapsed = 0; elapsed < 3000; elapsed++) {
    t.wait(1);
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      assertColor(opened.keys[key], t.key(key));
    }
  }
}

void test_pressing_a_lit_key_starts_its_mode() {
  StandInToy t(3);
  t.openMenu();
  t.press(1);
  assertPlaying(2, 0, t);
  t.settle();
  t.release(1);
  t.settle();
  t.press(1);
  assertPlaying(2, 1, t);
}

void test_unlit_keys_do_nothing_in_the_menu() {
  StandInToy t(3);
  t.openMenu();
  t.settle();
  for (uint8_t key = 3; key < 15; key++) {
    t.press(key);
    assertMenu(3, t);
    t.settle();
    t.release(key);
    assertMenu(3, t);
  }
}

void test_menu_ignores_input_until_all_corners_are_released() {
  StandInToy t(3);
  t.pressCorners();
  t.press(1);
  t.settle();
  t.release(1);
  t.press(2);  // held until after the corners are released
  t.release(0);
  t.settle();
  t.press(0);  // a corner that is pressed again is not a choice either
  t.settle();
  t.release(0);
  t.release(3);
  t.release(12);
  t.press(1);
  t.settle();
  t.release(1);
  t.release(15);
  t.release(2);
  assertMenu(3, t);
  t.settle();
  t.press(2);
  assertPlaying(3, 0, t);
}

void test_a_lit_corner_key_starts_its_mode_on_release() {
  const uint8_t modeCounts[] = {1, 4, 13};
  for (uint8_t i = 0; i < 3; i++) {
    StandInToy t(modeCounts[i]);
    t.openMenu();
    t.settle();
    t.press(CORNERS[i]);
    t.wait(300);
    assertMenu(modeCounts[i], t);
    t.release(CORNERS[i]);
    assertPlaying(CORNERS[i] + 1, 0, t);
  }
}

void test_releasing_one_of_several_held_corners_starts_its_mode() {
  StandInToy t(4);
  t.openMenu();
  t.settle();
  t.press(0);
  t.press(3);
  t.press(12);
  t.settle();
  t.release(12);  // not lit
  assertMenu(4, t);
  t.release(3);
  assertPlaying(4, 0, t);
  t.release(0);  // left over from the Menu
  assertPlaying(4, 0, t);
}

void test_all_corners_down_together_cancels_the_menu() {
  StandInToy t(4);
  t.openMenu();
  t.press(1);  // Mode 2 is current from here on
  t.settle();
  t.release(1);
  t.press(5);
  assertPlaying(2, 1, t);

  t.openMenu();
  t.settle();
  t.pressCorners();
  assertPlaying(2, 0, t);
  t.settle();
  t.releaseCorners();  // must neither choose Mode 1 nor reopen the Menu
  t.wait(10);
  assertPlaying(2, 0, t);
}

void test_menu_opens_again_after_a_cancel() {
  StandInToy t(4);
  t.openMenu();
  t.settle();
  t.pressCorners();
  t.settle();
  t.releaseCorners();
  t.openMenu();
  assertMenu(4, t);
}

void test_choosing_the_current_mode_starts_it_fresh() {
  StandInToy t(2);
  t.press(5);
  t.openMenu();
  t.settle();
  t.press(0);
  t.settle();
  t.release(0);
  assertPlaying(1, 0, t);
}

void test_keys_still_held_when_a_mode_starts_do_nothing_on_release() {
  StandInToy t(4);
  t.openMenu();
  t.settle();
  t.press(0);
  t.press(9);
  t.press(2);
  assertPlaying(3, 0, t);
  t.settle();
  t.release(0);
  t.release(9);
  t.release(2);
  t.wait(10);
  assertPlaying(3, 0, t);
}

void test_menu_closes_ten_seconds_after_the_corners_are_released() {
  StandInToy t(4);
  t.press(5);
  t.pressCorners();
  t.wait(30000);  // no timeout while the corners are held
  assertMenu(4, t);
  t.releaseCorners();
  t.wait(5000);
  t.press(9);  // not lit, so it does not extend the time
  t.wait(4999);
  assertMenu(4, t);
  t.wait(1);
  assertPlaying(1, 0, t);
}

void test_timeout_returns_to_the_last_chosen_mode() {
  StandInToy t(4);
  t.openMenu();
  t.press(2);
  t.openMenu();
  t.wait(10000);
  assertPlaying(3, 0, t);
}

void test_every_opening_of_the_menu_gets_the_full_time() {
  StandInToy t(4);
  t.openMenu();
  t.wait(9000);
  t.pressCorners();
  t.settle();
  t.releaseCorners();
  t.openMenu();
  t.wait(9999);
  assertMenu(4, t);
  t.wait(1);
  assertPlaying(1, 0, t);
}

void test_corner_held_through_the_timeout_chooses_nothing() {
  StandInToy t(4);
  t.openMenu();
  t.wait(9900);
  t.press(3);
  t.wait(100);
  assertPlaying(1, 0, t);
  t.release(3);
  assertPlaying(1, 0, t);
}

void test_key_events_after_the_timeout_go_to_the_mode() {
  StandInToy t(4);
  t.openMenu();
  t.now += 10000;  // the Key event arrives before the next update
  t.press(1);
  assertPlaying(1, 1, t);

  t.openMenu();
  t.settle();
  t.press(3);
  t.now += 10000;
  t.release(3);
  assertPlaying(1, 0, t);
}

void test_timeout_survives_the_clock_wrapping_around() {
  StandInToy t(4, 0xFFFFF000u);  // wraps around after 4096 ms
  t.openMenu();
  t.wait(1);
  assertMenu(4, t);
  t.wait(9998);
  assertMenu(4, t);
  t.wait(1);
  assertPlaying(1, 0, t);
}

void test_the_current_mode_stays_the_one_the_menu_was_opened_from() {
  StandInToy t(4);
  TEST_ASSERT_EQUAL_UINT8(1, t.toy.currentMode());
  t.openMenu();
  TEST_ASSERT_EQUAL_UINT8(1, t.toy.currentMode());
  t.press(2);
  TEST_ASSERT_EQUAL_UINT8(3, t.toy.currentMode());

  t.openMenu();
  t.settle();
  TEST_ASSERT_EQUAL_UINT8(3, t.toy.currentMode());
  t.pressCorners();  // cancels
  TEST_ASSERT_EQUAL_UINT8(3, t.toy.currentMode());
  t.settle();
  t.releaseCorners();

  t.openMenu();
  t.wait(9999);
  TEST_ASSERT_EQUAL_UINT8(3, t.toy.currentMode());
  t.wait(1);  // the timeout
  TEST_ASSERT_EQUAL_UINT8(3, t.toy.currentMode());
}

// Knows when it last started.
class StartTime : public Mode {
 public:
  uint32_t startedAt = 0;

  void start(ModeContext &context) override { startedAt = context.now; }
  void update(ModeContext &) override {}
  void keyPressed(uint8_t, ModeContext &) override {}
};

void test_mode_starts_at_the_time_at_which_the_menu_closes() {
  // By choosing a Mode, by cancelling and by the timeout.
  for (uint8_t way = 0; way < 3; way++) {
    StartTime mode;
    HandheldToy t(1, 0, 1000);
    t.modes[0] = &mode;
    t.toy.start(t.now);
    t.wait(500);
    t.openMenu();
    t.wait(5000);
    if (way == 0) t.choose(1);
    if (way == 1) t.pressCorners();
    if (way == 2) t.wait(5000);
    TEST_ASSERT_EQUAL_UINT32(t.now, mode.startedAt);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_menu_opens_once_all_corners_are_down_together);
  RUN_TEST(test_corners_pressed_one_after_another_do_not_open_the_menu);
  RUN_TEST(test_menu_lights_one_key_per_mode_in_distinct_colors);
  RUN_TEST(test_last_key_of_the_menu_is_white_and_nothing_moves);
  RUN_TEST(test_pressing_a_lit_key_starts_its_mode);
  RUN_TEST(test_unlit_keys_do_nothing_in_the_menu);
  RUN_TEST(test_menu_ignores_input_until_all_corners_are_released);
  RUN_TEST(test_a_lit_corner_key_starts_its_mode_on_release);
  RUN_TEST(test_releasing_one_of_several_held_corners_starts_its_mode);
  RUN_TEST(test_all_corners_down_together_cancels_the_menu);
  RUN_TEST(test_menu_opens_again_after_a_cancel);
  RUN_TEST(test_choosing_the_current_mode_starts_it_fresh);
  RUN_TEST(test_keys_still_held_when_a_mode_starts_do_nothing_on_release);
  RUN_TEST(test_menu_closes_ten_seconds_after_the_corners_are_released);
  RUN_TEST(test_timeout_returns_to_the_last_chosen_mode);
  RUN_TEST(test_every_opening_of_the_menu_gets_the_full_time);
  RUN_TEST(test_corner_held_through_the_timeout_chooses_nothing);
  RUN_TEST(test_key_events_after_the_timeout_go_to_the_mode);
  RUN_TEST(test_timeout_survives_the_clock_wrapping_around);
  RUN_TEST(test_the_current_mode_stays_the_one_the_menu_was_opened_from);
  RUN_TEST(test_mode_starts_at_the_time_at_which_the_menu_closes);
  return UNITY_END();
}
