// Which releases of Keys a Mode is told of, and when.

#include <initializer_list>

#include "../HandheldToy.h"

void setUp() {}
void tearDown() {}

// Shows on each Key how often its press and its release were told since the
// start, and how many milliseconds after the start the latest of them was.
class Listener : public Mode {
 public:
  void start(ModeContext &context) override { startedAt_ = context.now; }
  void update(ModeContext &) override {}
  void keyPressed(uint8_t key, ModeContext &context) override {
    context.frame.keys[key].r++;
    context.frame.keys[key].b = context.now - startedAt_;
  }
  void keyReleased(uint8_t key, ModeContext &context) override {
    context.frame.keys[key].g++;
    context.frame.keys[key].b = context.now - startedAt_;
  }

 private:
  uint32_t startedAt_ = 0;
};

struct ListeningToy : HandheldToy {
  Listener listeners[2];

  explicit ListeningToy(uint32_t startTime = 0)
      : HandheldToy(2, 0, startTime) {
    modes[0] = &listeners[0];
    modes[1] = &listeners[1];
    toy.start(now);
  }
};

static void assertTold(uint8_t presses, uint8_t releases, uint8_t key,
                       const HandheldToy &t) {
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(presses, t.key(key).r, "presses");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(releases, t.key(key).g, "releases");
}

void test_mode_is_told_of_the_release_of_every_key() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    ListeningToy t;
    t.press(key);
    t.wait(100);
    assertTold(1, 0, key, t);
    t.release(key);
    assertTold(1, 1, key, t);
    TEST_ASSERT_EQUAL_UINT8(100, t.key(key).b);
  }
}

void test_release_during_settling_is_told_as_of_when_the_key_had_settled() {
  for (uint32_t startTime : {0u, 0u - 10}) {  // the clock wraps around, or not
    ListeningToy t(startTime);
    t.tap(5);
    assertTold(1, 0, 5, t);
    t.wait(200);  // a late update
    assertTold(1, 1, 5, t);
    TEST_ASSERT_EQUAL_UINT8(Toy::DEBOUNCE_MS, t.key(5).b);
  }
}

void test_bouncing_contact_is_not_told_as_a_release() {
  ListeningToy t;
  for (uint8_t i = 0; i < 3; i++) {
    t.press(5);
    t.wait(4);
    t.release(5);
    t.wait(4);
  }
  t.press(5);
  t.wait(1000);
  assertTold(1, 0, 5, t);
}

void test_releases_of_the_corners_that_open_the_menu_are_not_told() {
  ListeningToy t;
  t.press(5);
  t.pressCorners();
  t.settle();
  t.release(5);
  t.releaseCorners();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(Toy::MENU_TIMEOUT_MS);
  TEST_ASSERT_TRUE(t.isDark());
}

void test_release_of_a_key_held_since_before_the_menu_is_not_told() {
  ListeningToy t;
  t.press(5);
  t.openMenu();
  t.wait(Toy::MENU_TIMEOUT_MS);  // starts the Mode again
  t.release(5);
  t.settle();
  TEST_ASSERT_TRUE(t.isDark());
  t.press(5);
  t.settle();
  t.release(5);
  assertTold(1, 1, 5, t);
}

void test_release_of_the_key_that_chose_the_mode_is_not_told() {
  ListeningToy t;
  for (uint8_t mode : {1, 2}) {  // the first is on a corner, unlike the other
    t.openMenu();
    t.settle();
    t.press(t.menuKey(mode));
    t.settle();
    t.release(t.menuKey(mode));
    t.settle();
    TEST_ASSERT_TRUE(t.isDark());
  }
}

void test_releases_of_the_corners_that_cancel_the_menu_are_not_told() {
  ListeningToy t;
  t.openMenu();
  t.settle();
  t.pressCorners();
  t.settle();
  t.releaseCorners();
  t.settle();
  TEST_ASSERT_TRUE(t.isDark());
}

// From the last press until the lights start to fade, and from then until they
// are dark.
static const uint32_t WAIT_MS = 2 * 60 * 1000;
static const uint32_t FADE_MS = 2000;

void test_release_during_sleep_is_told_as_of_when_time_stood_still() {
  for (uint32_t time : {WAIT_MS, WAIT_MS + 500, WAIT_MS + 5 * FADE_MS}) {
    ListeningToy t;
    t.toy.turnOnSleep();
    t.press(5);
    t.now += time;  // without an update before
    t.release(5);
    assertTold(1, 1, 5, t);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(WAIT_MS), t.key(5).b);
    t.wait(FADE_MS);
    TEST_ASSERT_TRUE(t.toy.isAsleep());  // as releases do not wake it
  }
}

void test_only_releases_of_presses_that_counted_are_told_after_waking() {
  ListeningToy t;
  t.toy.turnOnSleep();
  t.press(5);
  t.wait(WAIT_MS + FADE_MS);
  t.press(6);  // wakes the toy
  t.press(7);
  t.wait(1000);
  for (uint8_t key : {5, 6, 7}) t.release(key);
  assertTold(1, 1, 5, t);
  assertTold(0, 0, 6, t);
  assertTold(0, 0, 7, t);
  t.settle();
  t.press(6);
  t.settle();
  t.release(6);
  assertTold(1, 1, 6, t);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_mode_is_told_of_the_release_of_every_key);
  RUN_TEST(test_release_during_settling_is_told_as_of_when_the_key_had_settled);
  RUN_TEST(test_bouncing_contact_is_not_told_as_a_release);
  RUN_TEST(test_releases_of_the_corners_that_open_the_menu_are_not_told);
  RUN_TEST(test_release_of_a_key_held_since_before_the_menu_is_not_told);
  RUN_TEST(test_release_of_the_key_that_chose_the_mode_is_not_told);
  RUN_TEST(test_releases_of_the_corners_that_cancel_the_menu_are_not_told);
  RUN_TEST(test_release_during_sleep_is_told_as_of_when_time_stood_still);
  RUN_TEST(test_only_releases_of_presses_that_counted_are_told_after_waking);
  return UNITY_END();
}
