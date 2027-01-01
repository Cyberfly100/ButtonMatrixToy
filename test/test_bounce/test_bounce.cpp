// Key contacts bounce: a single press or release can be reported as several
// changes within a few milliseconds.

#include "../HandheldToy.h"

void setUp() {}
void tearDown() {}

static bool showsMenu(const StandInToy &t) {
  return t.toy.frame().keys[Toy::MODE_LIMIT - 1] == OFF;  // Modes light every Key
}

void test_corner_bouncing_when_let_go_after_opening_the_menu_chooses_nothing() {
  for (uint8_t last : CORNERS) {
    StandInToy t(4);
    t.pressCorners();
    t.wait(500);
    for (uint8_t corner : CORNERS) {
      if (corner != last) t.release(corner);
    }
    t.wait(100);
    t.release(last);
    t.wait(2);
    t.press(last);
    t.wait(2);
    t.release(last);
    t.wait(1000);
    TEST_ASSERT_TRUE(showsMenu(t));
    Settings toSave;
    TEST_ASSERT_FALSE(t.toy.takeSaveRequest(toSave));
    TEST_ASSERT_EQUAL_FLOAT(1, t.toy.brightness());

    t.press(1);  // and the Menu does take input
    assertPlaying(2, 0, t);
  }
}

void test_release_of_a_very_short_tap_is_acted_on_once_the_key_has_settled() {
  StandInToy t(4);
  t.openMenu();
  t.settle();
  t.press(3);  // a corner, which chooses at release
  t.wait(5);
  t.release(3);
  t.wait(24);
  TEST_ASSERT_TRUE(showsMenu(t));
  t.wait(1);
  assertPlaying(4, 0, t);
}

void test_press_is_acted_on_at_once_and_only_once_while_it_bounces() {
  StandInToy t(4);
  t.press(5);
  assertPlaying(1, 1, t);
  for (uint8_t i = 0; i < 7; i++) {
    t.wait(2);
    t.release(5);
    t.wait(2);
    t.press(5);
  }
  t.wait(1000);
  assertPlaying(1, 1, t);
}

void test_corner_that_bounces_when_pressed_and_stays_down_counts_as_held() {
  StandInToy t(4);
  t.press(0);
  t.wait(3);
  t.release(0);
  t.wait(3);
  t.press(0);
  t.wait(200);
  t.press(3);
  t.press(12);
  t.press(15);
  TEST_ASSERT_TRUE(showsMenu(t));
}

void test_key_can_be_pressed_again_once_it_has_settled() {
  StandInToy t(4);
  t.press(5);
  t.wait(30);
  t.release(5);
  t.wait(30);
  t.press(5);
  assertPlaying(1, 2, t);
}

void test_press_soon_after_a_release_is_acted_on_late_rather_than_lost() {
  StandInToy t(4);
  t.press(5);
  t.wait(100);
  t.release(5);
  t.wait(10);
  t.press(5);
  t.wait(19);
  assertPlaying(1, 1, t);
  t.wait(1);
  assertPlaying(1, 2, t);
}

void test_keys_settle_independently() {
  StandInToy t(4);
  for (uint8_t key = 0; key < KEY_COUNT - 1; key++) {  // never all corners
    t.press(key);
    t.wait(1);
    assertPlaying(1, key + 1, t);
  }
}

void test_settling_survives_the_clock_wrapping_around() {
  StandInToy t(4, 0xFFFFFFF6u);  // wraps around after 10 ms
  t.press(5);
  t.wait(8);
  t.release(5);
  t.press(5);
  t.wait(8);  // past the wrap
  t.release(5);
  t.press(5);
  assertPlaying(1, 1, t);
  t.release(5);
  t.wait(14);
  t.press(5);  // the release was accepted just now, so this is put off
  assertPlaying(1, 1, t);
  t.wait(30);
  assertPlaying(1, 2, t);
}

void test_key_untouched_for_a_whole_turn_of_the_clock_has_settled() {
  StandInToy t(4);
  t.press(5);
  t.wait(0x80000000u);
  t.wait(0x80000000u);
  t.release(5);  // the clock shows the time of the press again
  t.wait(0);
  t.now += 30;
  t.press(5);
  assertPlaying(1, 2, t);
}

// The Toy may not be updated for a while, for instance while it saves a Mode.

void test_put_off_release_comes_before_a_later_key_event() {
  StandInToy t(4);
  t.press(0);
  t.now += 5;
  t.release(0);
  t.now += 95;  // no update, so nothing has acted on the release yet
  t.press(3);
  t.press(12);
  t.press(15);
  assertPlaying(1, 4, t);
}

void test_put_off_changes_are_acted_on_in_the_order_they_became_due() {
  StandInToy t(4);
  t.openMenu();
  t.settle();
  t.press(3);
  t.now += 10;
  t.press(0);
  t.now += 5;
  t.release(0);
  t.release(3);
  t.wait(100);
  assertPlaying(4, 0, t);  // not Mode 1, although its Key comes first
}

void test_put_off_choice_counts_from_when_it_was_due_at_the_timeout() {
  for (uint8_t lateBy = 0; lateBy <= 1; lateBy++) {
    StandInToy t(4);
    t.openMenu();
    t.wait(9969 + lateBy);
    t.press(3);
    t.now += 5;
    t.release(3);
    t.wait(1000);  // the Menu has closed by now, unless Mode 4 was chosen
    assertPlaying(lateBy ? 1 : 4, 0, t);
  }
}

// Shows how much time went by between its start and the latest press.
class PressTime : public Mode {
 public:
  void start(ModeContext &context) override { startedAt_ = context.now; }
  void update(ModeContext &) override {}
  void keyPressed(uint8_t, ModeContext &context) override {
    context.frame.keys[0].r = context.now - startedAt_;
  }

 private:
  uint32_t startedAt_ = 0;
};

void test_mode_is_given_the_time_at_which_a_put_off_press_became_due() {
  PressTime mode;
  Mode *modes[] = {&mode};
  Toy toy(modes, 1, 0);
  toy.start(1000);
  toy.keyPressed(5, 1000);
  toy.keyReleased(5, 1040);
  toy.keyPressed(5, 1045);
  toy.update(1200);
  TEST_ASSERT_EQUAL_UINT8(70, toy.frame().keys[0].r);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_corner_bouncing_when_let_go_after_opening_the_menu_chooses_nothing);
  RUN_TEST(test_release_of_a_very_short_tap_is_acted_on_once_the_key_has_settled);
  RUN_TEST(test_press_is_acted_on_at_once_and_only_once_while_it_bounces);
  RUN_TEST(test_corner_that_bounces_when_pressed_and_stays_down_counts_as_held);
  RUN_TEST(test_key_can_be_pressed_again_once_it_has_settled);
  RUN_TEST(test_press_soon_after_a_release_is_acted_on_late_rather_than_lost);
  RUN_TEST(test_keys_settle_independently);
  RUN_TEST(test_settling_survives_the_clock_wrapping_around);
  RUN_TEST(test_key_untouched_for_a_whole_turn_of_the_clock_has_settled);
  RUN_TEST(test_put_off_release_comes_before_a_later_key_event);
  RUN_TEST(test_put_off_changes_are_acted_on_in_the_order_they_became_due);
  RUN_TEST(test_put_off_choice_counts_from_when_it_was_due_at_the_timeout);
  RUN_TEST(test_mode_is_given_the_time_at_which_a_put_off_press_became_due);
  return UNITY_END();
}
