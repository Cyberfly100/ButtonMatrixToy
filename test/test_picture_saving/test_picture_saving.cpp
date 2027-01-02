// When the toy saves the Picture.

#include "../PaintToy.h"

void setUp() {}
void tearDown() {}

static const uint32_t SAVE_AFTER_MS = 10000;
// The clock wraps around during the wait after the second one.
static const uint32_t START_TIMES[] = {0, 0xFFFFF000u};

static const uint8_t RED_NUMBER = 1;
static const uint8_t ORANGE_NUMBER = 2;
static const uint8_t YELLOW_NUMBER = 3;

static void assertNoSaveRequested(HandheldToy &t) {
  Settings toSave;
  TEST_ASSERT_FALSE(t.toy.takeSaveRequest(toSave));
}

static Settings takeOnlySaveRequest(HandheldToy &t) {
  Settings toSave;
  TEST_ASSERT_TRUE(t.toy.takeSaveRequest(toSave));
  assertNoSaveRequested(t);
  return toSave;
}

static void assertPicture(const Picture &expected, const Settings &settings) {
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected.keys, settings.picture.keys,
                                KEY_COUNT);
}

// Checks that only a Picture is to be saved, for a toy that plays Paint.
static void assertOneSaveRequested(const Picture &expected, HandheldToy &t) {
  const Settings toSave = takeOnlySaveRequest(t);
  assertPicture(expected, toSave);
  TEST_ASSERT_EQUAL_UINT8(PAINT, toSave.mode);
  TEST_ASSERT_EQUAL_UINT8(Toy::BRIGHTNESS_LEVELS, toSave.brightness);
}

void test_picture_is_saved_once_after_ten_seconds_without_a_change() {
  for (uint32_t startTime : START_TIMES) {
    PaintToy t(startTime);
    t.press(1);
    for (uint32_t i = 1; i < SAVE_AFTER_MS; i++) {
      if (i == 100) t.release(1);
      t.wait(1);
      assertNoSaveRequested(t);
    }
    t.wait(1);
    assertOneSaveRequested({{0, RED_NUMBER}}, t);
    for (uint32_t i = 0; i < 3 * SAVE_AFTER_MS; i++) {
      t.wait(1);
      assertNoSaveRequested(t);
    }
  }
}

void test_every_change_starts_the_ten_seconds_again() {
  PaintToy t(0xFFFFF000u);
  for (uint8_t i = 0; i < 4; i++) {
    t.press(1);
    t.settle();
    t.release(1);
    t.wait(SAVE_AFTER_MS - 1 - Toy::DEBOUNCE_MS);
    assertNoSaveRequested(t);
  }
  t.wait(1);
  assertOneSaveRequested({{0, RED_NUMBER + 3}}, t);
}

void test_saving_does_not_depend_on_how_often_the_toy_updates() {
  for (uint32_t startTime : START_TIMES) {
    PaintToy late(startTime);
    late.press(1);
    late.wait(60000);
    assertOneSaveRequested({{0, RED_NUMBER}}, late);

    // The ten seconds were over when the second Key was pressed.
    PaintToy never(startTime);
    never.press(1);
    never.now += SAVE_AFTER_MS;
    never.press(2);
    assertOneSaveRequested({{0, RED_NUMBER}}, never);
    never.wait(SAVE_AFTER_MS - 1);
    assertNoSaveRequested(never);
    never.wait(1);
    assertOneSaveRequested({{0, RED_NUMBER, RED_NUMBER}}, never);

    PaintToy justBefore(startTime);
    justBefore.press(1);
    justBefore.now += SAVE_AFTER_MS - 1;
    justBefore.press(2);
    assertNoSaveRequested(justBefore);
  }
}

void test_picture_that_is_as_saved_is_not_saved_again() {
  PaintToy t;
  t.wait(2 * SAVE_AFTER_MS);
  assertNoSaveRequested(t);  // still empty

  t.paint(1);
  t.wait(SAVE_AFTER_MS);
  assertOneSaveRequested({{0, RED_NUMBER}}, t);
  t.paint(1, PAINT_COLORS);  // once through all the colors
  t.wait(2 * SAVE_AFTER_MS);
  assertNoSaveRequested(t);
  t.openMenu();
  t.wait(Toy::MENU_TIMEOUT_MS);
  assertNoSaveRequested(t);
}

void test_picture_is_saved_at_once_when_the_menu_opens() {
  PaintToy t(0xFFFFFF00u);
  t.paint(0, 2);
  t.paint(5);
  for (uint8_t corner : CORNERS) {
    assertNoSaveRequested(t);
    t.press(corner);
    t.settle();
  }
  TEST_ASSERT_TRUE(t.showsMenu());
  // Without the presses of the corners.
  assertOneSaveRequested({{ORANGE_NUMBER, 0, 0, 0, 0, ORANGE_NUMBER}}, t);
  t.releaseCorners();
  t.wait(Toy::MENU_TIMEOUT_MS);
  t.wait(2 * SAVE_AFTER_MS);
  assertNoSaveRequested(t);
}

void test_opening_the_menu_without_painting_requests_no_save() {
  PaintToy t;
  t.openMenu();
  t.wait(Toy::MENU_TIMEOUT_MS);
  t.wait(2 * SAVE_AFTER_MS);
  assertNoSaveRequested(t);
}

// The corners were held for so long that they were saved as painted.
void test_corners_of_the_menu_do_not_stay_in_the_saved_picture() {
  PaintToy t;
  t.press(0);
  t.press(3);
  t.press(12);
  t.wait(SAVE_AFTER_MS);
  takeOnlySaveRequest(t);
  t.press(15);
  assertOneSaveRequested({}, t);
}

// Chooses a Mode in the Menu.
static void choose(uint8_t mode, HandheldToy &t) {
  t.openMenu();
  t.settle();
  t.tap(mode - 1);
  t.settle();
}

void test_later_saves_for_other_reasons_keep_the_picture() {
  PaintToy t;
  t.paint(5, 3);
  choose(4, t);  // as one save, if the first one was not taken yet
  Settings toSave = takeOnlySaveRequest(t);
  TEST_ASSERT_EQUAL_UINT8(4, toSave.mode);
  assertPicture({{0, 0, 0, 0, 0, YELLOW_NUMBER}}, toSave);

  t.openMenu();
  t.tap(13);  // a Brightness
  t.wait(Toy::MENU_TIMEOUT_MS);
  toSave = takeOnlySaveRequest(t);
  TEST_ASSERT_EQUAL_UINT8(2, toSave.brightness);
  assertPicture({{0, 0, 0, 0, 0, YELLOW_NUMBER}}, toSave);
}

// Finishes a Run as soon as it is started, and takes its score from the Key.
class OnePress : public Mode {
 public:
  void start(ModeContext &) override {}
  void update(ModeContext &) override {}
  void keyPressed(uint8_t key, ModeContext &context) override {
    context.bestScore.report(key, context.now, 0);
  }
  uint8_t highestPossibleScore() const override { return KEY_COUNT; }
};

void test_saving_keeps_the_best_scores_and_they_keep_the_picture() {
  OnePress onePress;
  Paint paint;
  Mode *modes[] = {&onePress, &paint};
  Toy toy(modes, 2, 0);
  toy.start(0, {2, 3, {4}, {}});
  toy.keyPressed(5, 0);
  toy.update(SAVE_AFTER_MS);
  Settings toSave;
  TEST_ASSERT_TRUE(toy.takeSaveRequest(toSave));
  TEST_ASSERT_EQUAL_UINT8(2, toSave.mode);
  TEST_ASSERT_EQUAL_UINT8(3, toSave.brightness);
  TEST_ASSERT_EQUAL_UINT8(4, toSave.bestScores[0]);
  assertPicture({{0, 0, 0, 0, 0, RED_NUMBER}}, toSave);

  // Then a new Best Score in the other Mode.
  for (uint8_t corner : CORNERS) toy.keyPressed(corner, 20000);
  for (uint8_t corner : CORNERS) toy.keyReleased(corner, 21000);
  toy.keyPressed(0, 22000);
  toy.keyReleased(0, 23000);
  TEST_ASSERT_TRUE(toy.takeSaveRequest(toSave));
  TEST_ASSERT_EQUAL_UINT8(1, toSave.mode);
  toy.keyPressed(9, 24000);
  toy.update(24000);
  TEST_ASSERT_TRUE(toy.takeSaveRequest(toSave));
  TEST_ASSERT_EQUAL_UINT8(9, toSave.bestScores[0]);
  assertPicture({{0, 0, 0, 0, 0, RED_NUMBER}}, toSave);
}

void test_restarted_toy_shows_the_saved_picture_and_does_not_save_it_again() {
  PaintToy t;
  t.paint(5);
  t.paint(6, 2);
  t.wait(SAVE_AFTER_MS);
  const Settings saved = takeOnlySaveRequest(t);
  PaintToy restarted;
  restarted.toy.start(0, saved);
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    assertColor(t.key(key), restarted.key(key));
  }
  restarted.wait(2 * SAVE_AFTER_MS);
  assertNoSaveRequested(restarted);
}

void test_colors_that_do_not_exist_are_saved_as_dark_with_the_next_change() {
  PaintToy t;
  t.toy.start(0, {PAINT, Toy::NO_BRIGHTNESS, {}, {{9, 255, 1}}});
  t.wait(2 * SAVE_AFTER_MS);
  assertNoSaveRequested(t);
  t.paint(5);
  t.wait(SAVE_AFTER_MS);
  assertOneSaveRequested({{0, 0, RED_NUMBER, 0, 0, RED_NUMBER}}, t);
}

void test_picture_is_saved_before_the_toy_sleeps() {
  PaintToy t;
  t.toy.turnOnSleep();
  t.press(5);
  t.wait(60 * 60 * 1000);  // without any update in between
  t.wait(0);
  TEST_ASSERT_TRUE(t.toy.isAsleep());
  TEST_ASSERT_FALSE(t.toy.canStandStill());
  assertOneSaveRequested({{0, 0, 0, 0, 0, RED_NUMBER}}, t);
  TEST_ASSERT_TRUE(t.toy.canStandStill());
}

// Changes the Picture by itself just before the toy goes to Sleep.
class LatePainter : public Mode {
 public:
  void start(ModeContext &) override {}
  void update(ModeContext &context) override {
    if (context.now >= Sleep::WAIT_MS - 1) context.picture.keys[7] = 4;
  }
  void keyPressed(uint8_t, ModeContext &) override {}
};

void test_picture_is_saved_once_asleep_if_the_ten_seconds_are_not_over() {
  LatePainter painter;
  Mode *modes[] = {&painter};
  Toy toy(modes, 1, 0);
  toy.turnOnSleep();
  toy.start(0);
  Settings toSave;
  toy.update(Sleep::WAIT_MS - 1);
  toy.update(Sleep::WAIT_MS + Sleep::FADE_MS - 1);
  TEST_ASSERT_FALSE(toy.takeSaveRequest(toSave));  // would interrupt the fade
  toy.update(Sleep::WAIT_MS + Sleep::FADE_MS);
  TEST_ASSERT_TRUE(toy.isAsleep());
  TEST_ASSERT_FALSE(toy.canStandStill());
  TEST_ASSERT_TRUE(toy.takeSaveRequest(toSave));
  TEST_ASSERT_EQUAL_UINT8(4, toSave.picture.keys[7]);
  TEST_ASSERT_TRUE(toy.canStandStill());
  toy.keyPressed(5, 2 * Sleep::WAIT_MS);
  toy.update(2 * Sleep::WAIT_MS + 2 * SAVE_AFTER_MS);
  TEST_ASSERT_FALSE(toy.takeSaveRequest(toSave));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_picture_is_saved_once_after_ten_seconds_without_a_change);
  RUN_TEST(test_every_change_starts_the_ten_seconds_again);
  RUN_TEST(test_saving_does_not_depend_on_how_often_the_toy_updates);
  RUN_TEST(test_picture_that_is_as_saved_is_not_saved_again);
  RUN_TEST(test_picture_is_saved_at_once_when_the_menu_opens);
  RUN_TEST(test_opening_the_menu_without_painting_requests_no_save);
  RUN_TEST(test_corners_of_the_menu_do_not_stay_in_the_saved_picture);
  RUN_TEST(test_later_saves_for_other_reasons_keep_the_picture);
  RUN_TEST(test_saving_keeps_the_best_scores_and_they_keep_the_picture);
  RUN_TEST(
      test_restarted_toy_shows_the_saved_picture_and_does_not_save_it_again);
  RUN_TEST(
      test_colors_that_do_not_exist_are_saved_as_dark_with_the_next_change);
  RUN_TEST(test_picture_is_saved_before_the_toy_sleeps);
  RUN_TEST(test_picture_is_saved_once_asleep_if_the_ten_seconds_are_not_over);
  return UNITY_END();
}
