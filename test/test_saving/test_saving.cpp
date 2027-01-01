#include "../HandheldToy.h"

void setUp() {}
void tearDown() {}

static const uint8_t MODE_COUNT = 4;

// A toy with four stand-in Modes, powered on with the given saved Mode.
struct SavingToy : StandInToy {
  explicit SavingToy(uint8_t savedMode,
                     uint8_t savedBrightness = Toy::NO_BRIGHTNESS)
      : StandInToy(MODE_COUNT, 0, savedMode, savedBrightness) {}
};

void test_toy_starts_directly_in_the_saved_mode() {
  for (uint8_t number = 1; number <= MODE_COUNT; number++) {
    SavingToy t(number);
    assertPlaying(number, 0, t);
  }
}

void test_without_a_saved_mode_the_toy_starts_in_mode_1() {
  SavingToy t(Toy::NO_MODE);
  assertPlaying(1, 0, t);
}

void test_a_saved_mode_that_does_not_exist_starts_mode_1() {
  const uint8_t invalid[] = {5, 17, 255};
  for (uint8_t number : invalid) {
    SavingToy t(number);
    assertPlaying(1, 0, t);
  }
}

static void assertNoSaveRequested(SavingToy &t) {
  Settings toSave;
  TEST_ASSERT_FALSE(t.toy.takeSaveRequest(toSave));
}

static void assertOneSaveRequested(uint8_t mode, SavingToy &t,
                                   uint8_t brightness = 4) {
  Settings toSave;
  TEST_ASSERT_TRUE(t.toy.takeSaveRequest(toSave));
  TEST_ASSERT_EQUAL_UINT8(mode, toSave.mode);
  TEST_ASSERT_EQUAL_UINT8(brightness, toSave.brightness);
  assertNoSaveRequested(t);
}

void test_starting_the_toy_requests_no_save() {
  const uint8_t saved[] = {Toy::NO_MODE, 1, 3, 200};
  for (uint8_t number : saved) {
    SavingToy t(number);
    t.wait(10);
    assertNoSaveRequested(t);
  }
}

void test_choosing_a_different_mode_requests_one_save() {
  SavingToy t(3);
  t.openMenu();
  assertNoSaveRequested(t);
  t.tap(1);
  assertOneSaveRequested(2, t);
  t.wait(10);
  assertNoSaveRequested(t);

  t.openMenu();
  t.settle();
  t.tap(0);  // a corner, which chooses at release
  t.settle();
  assertOneSaveRequested(1, t);
}

void test_choosing_the_current_mode_requests_no_save() {
  SavingToy t(3);
  t.openMenu();
  t.tap(2);
  assertPlaying(3, 0, t);
  assertNoSaveRequested(t);
}

void test_cancelling_the_menu_requests_no_save() {
  SavingToy t(3);
  t.openMenu();
  t.settle();
  t.pressCorners();
  assertPlaying(3, 0, t);
  assertNoSaveRequested(t);
}

void test_menu_timeout_requests_no_save() {
  SavingToy t(3);
  t.openMenu();
  t.wait(10000);
  assertPlaying(3, 0, t);
  assertNoSaveRequested(t);
}

void test_brightness_is_saved_once_when_the_menu_closes() {
  // By choosing a Mode, by the timeout and by cancelling.
  for (uint8_t way = 0; way < 3; way++) {
    SavingToy t(3);
    t.openMenu();
    t.settle();
    t.tap(13);
    t.wait(500);
    t.tap(14);
    t.wait(500);
    assertNoSaveRequested(t);
    if (way == 0) t.tap(1);
    if (way == 1) t.wait(10000);
    if (way == 2) t.pressCorners();
    assertOneSaveRequested(way == 0 ? 2 : 3, t, 3);
  }
}

void test_returning_to_the_saved_brightness_requests_no_save() {
  SavingToy t(3, 2);
  t.openMenu();
  t.tap(14);
  t.settle();
  t.tap(13);
  t.wait(10000);
  assertPlaying(3, 0, t);
  assertNoSaveRequested(t);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_toy_starts_directly_in_the_saved_mode);
  RUN_TEST(test_without_a_saved_mode_the_toy_starts_in_mode_1);
  RUN_TEST(test_a_saved_mode_that_does_not_exist_starts_mode_1);
  RUN_TEST(test_starting_the_toy_requests_no_save);
  RUN_TEST(test_choosing_a_different_mode_requests_one_save);
  RUN_TEST(test_choosing_the_current_mode_requests_no_save);
  RUN_TEST(test_cancelling_the_menu_requests_no_save);
  RUN_TEST(test_menu_timeout_requests_no_save);
  RUN_TEST(test_brightness_is_saved_once_when_the_menu_closes);
  RUN_TEST(test_returning_to_the_saved_brightness_requests_no_save);
  return UNITY_END();
}
