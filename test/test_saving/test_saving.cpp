#include <initializer_list>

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
  t.choose(2);
  assertOneSaveRequested(2, t);
  t.wait(10);
  assertNoSaveRequested(t);

  t.switchTo(1);  // on a corner, unlike the other
  assertOneSaveRequested(1, t);
}

void test_choosing_the_current_mode_requests_no_save() {
  SavingToy t(3);
  t.switchTo(3);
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

// The ways from the Brightness screen to the Mode: by the corners or the time,
// straight or through the Menu.
struct WayOut {
  bool throughMenu;
  bool byCorners;
};
static const WayOut WAYS_OUT[] = {
    {false, true}, {false, false}, {true, true}, {true, false}};

static void leaveBrightness(const WayOut &way, SavingToy &t) {
  if (way.throughMenu) {
    t.returnToMenu();
    TEST_ASSERT_TRUE(t.showsMenu());
    t.wait(500);
    assertNoSaveRequested(t);
  }
  if (way.byCorners) {
    t.settle();  // in case a corner has just been tapped
    t.pressCorners();
  } else {
    t.wait(10000);
  }
  assertPlaying(3, 0, t);
}

void test_brightness_is_saved_once_when_the_menu_closes() {
  for (const WayOut &way : WAYS_OUT) {
    for (uint8_t level = 1; level <= 3; level++) {
      SavingToy t(3);
      t.openMenu();
      const uint8_t levels[] = {2, 1, 4, 3, level};
      for (uint8_t tried : levels) {
        t.chooseBrightness(tried);
        assertNoSaveRequested(t);
        t.wait(500);
        assertNoSaveRequested(t);
      }
      leaveBrightness(way, t);
      assertOneSaveRequested(3, t, level);
      t.settle();
      t.releaseCorners();
      t.wait(20000);
      assertNoSaveRequested(t);
      t.switchTo(2);  // saves the level along
      assertOneSaveRequested(2, t, level);
    }
  }
}

void test_returning_to_the_saved_brightness_requests_no_save() {
  for (const WayOut &way : WAYS_OUT) {
    for (uint8_t level = 1; level <= 4; level++) {
      SavingToy t(3, level);
      t.openMenu();
      t.chooseBrightness(level % 4 + 1);
      t.chooseBrightness(level);
      leaveBrightness(way, t);
      assertNoSaveRequested(t);
    }
  }
}

void test_leaving_the_brightness_screen_without_a_choice_requests_no_save() {
  for (const WayOut &way : WAYS_OUT) {
    SavingToy t(3, 2);
    t.openMenu();
    t.openBrightness();
    t.wait(500);
    leaveBrightness(way, t);
    assertNoSaveRequested(t);
  }
}

void test_brightness_is_saved_once_after_going_back_and_forth() {
  SavingToy t(3, 2);
  t.openMenu();
  for (uint8_t level : {1, 4, 3}) {
    t.chooseBrightness(level);
    t.returnToMenu();
    t.wait(500);
    assertNoSaveRequested(t);
  }
  t.choose(2);  // both as one
  assertOneSaveRequested(2, t, 3);

  t.openMenu();
  t.chooseBrightness(1);
  t.returnToMenu();
  t.choose(2);  // only the level is another one
  assertOneSaveRequested(2, t, 1);

  t.openMenu();
  t.chooseBrightness(4);
  t.returnToMenu();
  t.chooseBrightness(1);
  t.returnToMenu();
  t.choose(2);
  assertNoSaveRequested(t);
}

// Finishes a Run with each press, always with the same score.
class OnePress : public Mode {
 public:
  void start(ModeContext &) override {}
  void update(ModeContext &) override {}
  void keyPressed(uint8_t, ModeContext &context) override {
    context.bestScore.report(SCORE, context.now, 0);
  }
  uint8_t highestPossibleScore() const override { return SCORE; }

 private:
  static const uint8_t SCORE = 5;
};

// The Menu has room for more Modes than there are Best Scores.
void test_modes_beyond_the_best_scores_change_nothing_that_is_saved() {
  OnePress onePress;
  HandheldToy t(15, 0, 0);
  for (uint8_t i = 0; i < 15; i++) t.modes[i] = &onePress;
  Settings saved = onlySaved(13, 4);
  for (uint8_t i = 0; i < 12; i++) saved.bestScores[i] = i % 5;
  // Colors below and above that score, should they be taken for one.
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    saved.picture.keys[key] = key % 2 ? 8 : 1;
  }
  t.toy.start(t.now, saved);
  for (uint8_t mode : {14, 15, 13}) {
    t.switchTo(mode);
    saved.mode = mode;
    Settings toSave;
    TEST_ASSERT_TRUE(t.toy.takeSaveRequest(toSave));
    TEST_ASSERT_TRUE(toSave == saved);
    t.settle();
    t.settle();
    t.tap(10);
    t.wait(1000);
    TEST_ASSERT_FALSE(t.toy.takeSaveRequest(toSave));
  }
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
  RUN_TEST(
      test_leaving_the_brightness_screen_without_a_choice_requests_no_save);
  RUN_TEST(test_brightness_is_saved_once_after_going_back_and_forth);
  RUN_TEST(test_modes_beyond_the_best_scores_change_nothing_that_is_saved);
  return UNITY_END();
}
