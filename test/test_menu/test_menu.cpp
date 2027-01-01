#include <Toy.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

// A stand-in Mode that shows its number and how often a Key was pressed since
// it started, in a color the Menu never uses.
class StandIn : public Mode {
 public:
  uint8_t number = 0;

  void start(ModeContext &context) override {
    presses_ = 0;
    draw(context);
  }
  void update(ModeContext &context) override { draw(context); }
  void keyPressed(uint8_t, ModeContext &context) override {
    presses_++;
    draw(context);
  }

 private:
  void draw(ModeContext &context) {
    for (Color &key : context.frame.keys) key = {number, presses_, 77};
  }

  uint8_t presses_ = 0;
};

// The corner Keys by their number in code.
static const uint8_t CORNERS[] = {0, 3, 12, 15};

// A toy with stand-in Modes, powered on at the given time in Mode 1.
struct MenuToy {
  StandIn standIns[KEY_COUNT];
  Mode *modes[KEY_COUNT] = {};
  Toy toy;
  uint32_t now;

  explicit MenuToy(uint8_t modeCount, uint32_t startTime = 0)
      : toy(modes, modeCount, 0), now(startTime) {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      standIns[i].number = i + 1;
      modes[i] = &standIns[i];
    }
    toy.start(now);
  }

  void press(uint8_t key) { toy.keyPressed(key, now); }
  void release(uint8_t key) { toy.keyReleased(key, now); }
  void wait(uint32_t duration) {
    now += duration;
    toy.update(now);
  }
  void pressCorners() {
    for (uint8_t corner : CORNERS) press(corner);
  }
  void releaseCorners() {
    for (uint8_t corner : CORNERS) release(corner);
  }
  void openMenu() {
    pressCorners();
    releaseCorners();
  }
};

static void assertPlaying(uint8_t number, uint8_t presses, const MenuToy &t) {
  for (const Color &key : t.toy.frame().keys) {
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(77, key.b, "no Mode is showing");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(number, key.r, "Mode number");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(presses, key.g, "presses since start");
  }
}

static void assertMenu(uint8_t modeCount, const MenuToy &t) {
  const Frame &frame = t.toy.frame();
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    TEST_ASSERT_EQUAL_MESSAGE(i < modeCount, frame.keys[i] != OFF, "Key lit");
    for (uint8_t j = 0; j < i && i < modeCount; j++) {
      TEST_ASSERT_TRUE_MESSAGE(frame.keys[i] != frame.keys[j], "same color");
    }
  }
}

void test_menu_opens_once_all_corners_are_down_together() {
  MenuToy t(2);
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
  MenuToy t(2);
  for (uint8_t corner : CORNERS) {
    t.press(corner);
    t.release(corner);
  }
  assertPlaying(1, 4, t);
}

void test_menu_lights_one_key_per_mode_in_distinct_colors() {
  for (uint8_t count = 1; count <= KEY_COUNT; count++) {
    MenuToy t(count);
    t.openMenu();
    assertMenu(count, t);
  }
}

void test_pressing_a_lit_key_starts_its_mode() {
  MenuToy t(3);
  t.openMenu();
  t.press(1);
  assertPlaying(2, 0, t);
  t.release(1);
  t.press(1);
  assertPlaying(2, 1, t);
}

void test_unlit_keys_do_nothing_in_the_menu() {
  MenuToy t(3);
  t.openMenu();
  for (uint8_t key = 3; key < KEY_COUNT; key++) {
    t.press(key);
    t.release(key);
    assertMenu(3, t);
  }
}

void test_menu_ignores_input_until_all_corners_are_released() {
  MenuToy t(3);
  t.pressCorners();
  t.press(1);
  t.release(1);
  t.press(2);  // held until after the corners are released
  t.release(0);
  t.press(0);  // a corner that bounces is not a choice either
  t.release(0);
  t.release(3);
  t.release(12);
  t.press(1);
  t.release(1);
  t.release(15);
  t.release(2);
  assertMenu(3, t);
  t.press(2);
  assertPlaying(3, 0, t);
}

void test_a_lit_corner_key_starts_its_mode_on_release() {
  const uint8_t modeCounts[] = {1, 4, 13, 16};
  for (uint8_t i = 0; i < 4; i++) {
    MenuToy t(modeCounts[i]);
    t.openMenu();
    t.press(CORNERS[i]);
    t.wait(300);
    assertMenu(modeCounts[i], t);
    t.release(CORNERS[i]);
    assertPlaying(CORNERS[i] + 1, 0, t);
  }
}

void test_releasing_one_of_several_held_corners_starts_its_mode() {
  MenuToy t(4);
  t.openMenu();
  t.press(0);
  t.press(3);
  t.press(12);
  t.release(12);  // not lit
  assertMenu(4, t);
  t.release(3);
  assertPlaying(4, 0, t);
  t.release(0);  // left over from the Menu
  assertPlaying(4, 0, t);
}

void test_all_corners_down_together_cancels_the_menu() {
  MenuToy t(4);
  t.openMenu();
  t.press(1);  // Mode 2 is current from here on
  t.release(1);
  t.press(5);
  assertPlaying(2, 1, t);

  t.openMenu();
  t.pressCorners();
  assertPlaying(2, 0, t);
  t.releaseCorners();  // must neither choose Mode 1 nor reopen the Menu
  t.wait(10);
  assertPlaying(2, 0, t);
}

void test_menu_opens_again_after_a_cancel() {
  MenuToy t(4);
  t.openMenu();
  t.pressCorners();
  t.releaseCorners();
  t.openMenu();
  assertMenu(4, t);
}

void test_choosing_the_current_mode_starts_it_fresh() {
  MenuToy t(2);
  t.press(5);
  t.openMenu();
  t.press(0);
  t.release(0);
  assertPlaying(1, 0, t);
}

void test_keys_still_held_when_a_mode_starts_do_nothing_on_release() {
  MenuToy t(4);
  t.openMenu();
  t.press(0);
  t.press(9);
  t.press(2);
  assertPlaying(3, 0, t);
  t.release(0);
  t.release(9);
  t.release(2);
  t.wait(10);
  assertPlaying(3, 0, t);
}

void test_menu_closes_ten_seconds_after_the_corners_are_released() {
  MenuToy t(4);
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
  MenuToy t(4);
  t.openMenu();
  t.press(2);
  t.openMenu();
  t.wait(10000);
  assertPlaying(3, 0, t);
}

void test_every_opening_of_the_menu_gets_the_full_time() {
  MenuToy t(4);
  t.openMenu();
  t.wait(9000);
  t.pressCorners();
  t.releaseCorners();
  t.openMenu();
  t.wait(9999);
  assertMenu(4, t);
  t.wait(1);
  assertPlaying(1, 0, t);
}

void test_corner_held_through_the_timeout_chooses_nothing() {
  MenuToy t(4);
  t.openMenu();
  t.wait(9900);
  t.press(3);
  t.wait(100);
  assertPlaying(1, 0, t);
  t.release(3);
  assertPlaying(1, 0, t);
}

void test_key_events_after_the_timeout_go_to_the_mode() {
  MenuToy t(4);
  t.openMenu();
  t.now += 10000;  // the Key event arrives before the next update
  t.press(1);
  assertPlaying(1, 1, t);

  t.openMenu();
  t.press(3);
  t.now += 10000;
  t.release(3);
  assertPlaying(1, 0, t);
}

void test_timeout_survives_the_clock_wrapping_around() {
  MenuToy t(4, 0xFFFFF000u);  // wraps around after 4096 ms
  t.openMenu();
  t.wait(1);
  assertMenu(4, t);
  t.wait(9998);
  assertMenu(4, t);
  t.wait(1);
  assertPlaying(1, 0, t);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_menu_opens_once_all_corners_are_down_together);
  RUN_TEST(test_corners_pressed_one_after_another_do_not_open_the_menu);
  RUN_TEST(test_menu_lights_one_key_per_mode_in_distinct_colors);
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
  return UNITY_END();
}
