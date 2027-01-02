#include <algorithm>
#include <initializer_list>

#include "../PaintToy.h"
#include "../PerceivedColor.h"
#include "../RunChecks.h"

void setUp() {}
void tearDown() {}

void test_presses_step_a_key_through_the_colors_and_start_over() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    PaintToy t;
    for (uint8_t i = 0; i < 2 * PAINT_COLORS; i++) {
      t.press(key);  // takes effect at once, without an update
      TEST_ASSERT_EQUAL_UINT8(key, t.litKey());
      assertColor(paintColor(i % PAINT_COLORS), t.key(key));
      t.settle();
      t.release(key);
      t.settle();
      TEST_ASSERT_EQUAL_UINT8(key, t.litKey());
      assertColor(paintColor(i % PAINT_COLORS), t.key(key));
    }
  }
}

// A Key and the place of its color in the order.
struct Painted {
  uint8_t key;
  uint8_t place;
};

// Checks that these Keys have these colors, and that all others are dark.
static void checkPicture(std::initializer_list<Painted> picture,
                         const HandheldToy &t) {
  Color expected[KEY_COUNT] = {};
  for (const Painted &painted : picture) {
    expected[painted.key] = paintColor(painted.place);
  }
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    assertColor(expected[key], t.key(key));
  }
}

// Whether the smaller of two channels is between these shares of the larger.
static void checkShare(double least, double most, uint8_t smaller,
                       uint8_t larger) {
  TEST_ASSERT_TRUE_MESSAGE(smaller >= least * larger, "too little of it");
  TEST_ASSERT_TRUE_MESSAGE(smaller <= most * larger, "too much of it");
}

void test_colors_are_the_eight_in_their_order() {
  const Color red = paintColor(RED);
  assertColor({red.r, 0, 0}, red);
  const Color orange = paintColor(ORANGE);
  assertColor({orange.r, orange.g, 0}, orange);
  checkShare(0.2, 0.5, orange.g, orange.r);
  const Color yellow = paintColor(YELLOW);
  assertColor({yellow.r, yellow.g, 0}, yellow);
  checkShare(0.7, 1, yellow.g, yellow.r);
  const Color green = paintColor(GREEN);
  assertColor({0, green.g, 0}, green);
  const Color turquoise = paintColor(TURQUOISE);
  assertColor({0, turquoise.g, turquoise.b}, turquoise);
  checkShare(0.6, 1, turquoise.b, turquoise.g);
  const Color blue = paintColor(BLUE);
  assertColor({0, 0, blue.b}, blue);
  const Color violet = paintColor(VIOLET);
  assertColor({violet.r, 0, violet.b}, violet);
  checkShare(0.5, 0.9, violet.r, violet.b);
  checkBrightWhite(paintColor(WHITE_PAINT));
}

// What the lights show of a color at a level of Brightness.
static Color dimmed(const Color &color, double level) {
  return {static_cast<uint8_t>(lround(color.r * level)),
          static_cast<uint8_t>(lround(color.g * level)),
          static_cast<uint8_t>(lround(color.b * level))};
}

void test_colors_are_clearly_different_at_every_brightness() {
  // The closest that Pairs ever brings two colors, and that at full Brightness.
  static const double CLEARLY_DIFFERENT = 7;
  for (double level : {0.1, 0.25, 0.5, 1.0}) {
    for (uint8_t i = 0; i < PAINT_COLORS; i++) {
      const Color color = dimmed(paintColor(i), level);
      TEST_ASSERT_TRUE(perceivedDistance(color, OFF) > CLEARLY_DIFFERENT);
      for (uint8_t j = 0; j < i; j++) {
        const Color other = dimmed(paintColor(j), level);
        TEST_ASSERT_TRUE(perceivedDistance(color, other) > CLEARLY_DIFFERENT);
      }
    }
  }
}

void test_no_color_draws_more_current_than_white() {
  const uint16_t white = 3 * paintColor(WHITE_PAINT).r;
  for (uint8_t i = 0; i < PAINT_COLORS; i++) {
    const Color color = paintColor(i);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(white, color.r + color.g + color.b);
  }
}

void test_painted_keys_keep_their_colors() {
  PaintToy t(0xFFFFF000u);  // the clock wraps around after 4096 ms
  t.paint(1);
  t.paint(6, 3);
  for (uint32_t elapsed = 0; elapsed < 20000; elapsed += 10) {
    t.wait(10);
    checkPicture({{1, RED}, {6, YELLOW}}, t);
  }
}

void test_next_key_gets_the_color_painted_last() {
  for (uint8_t place = 0; place < PAINT_COLORS; place++) {
    PaintToy t;
    t.paint(4, place + 1);
    t.paint(9);
    t.paint(10);
    checkPicture({{4, place}, {9, place}, {10, place}}, t);
  }
}

void test_painting_over_takes_the_color_painted_last() {
  PaintToy t;
  t.paint(4, 3);
  t.paint(9, 4);  // yellow first, and then on to blue
  t.paint(4);
  checkPicture({{4, BLUE}, {9, BLUE}}, t);
}

void test_key_that_has_the_color_already_steps_on_however_it_got_it() {
  PaintToy t;
  t.paint(4);
  t.paint(9);
  t.paint(4);  // red as well, though another Key was pressed in between
  checkPicture({{4, ORANGE}, {9, RED}}, t);
  t.paint(9);
  t.paint(9);
  checkPicture({{4, ORANGE}, {9, YELLOW}}, t);
}

void test_several_held_keys_are_painted_each() {
  PaintToy t;
  for (uint8_t key : {1, 2, 5, 9}) t.press(key);
  checkPicture({{1, RED}, {2, RED}, {5, RED}, {9, RED}}, t);
}

// How long a Key is held until it goes dark.
static const uint32_t ERASE_MS = 500;

void test_key_goes_dark_after_it_was_held() {
  for (uint32_t startTime : {0u, 0u - 200}) {  // the clock wraps around, or not
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      PaintToy t(startTime);
      t.paint(otherKey(key), 3);
      t.press(key);
      for (uint32_t elapsed = 0; elapsed < ERASE_MS; elapsed++) {
        checkPicture({{key, YELLOW}, {otherKey(key), YELLOW}}, t);
        t.wait(1);
      }
      checkPicture({{otherKey(key), YELLOW}}, t);
      t.release(key);
      t.wait(1000);
      checkPicture({{otherKey(key), YELLOW}}, t);
    }
  }
}

void test_erasing_does_not_depend_on_how_often_the_toy_updates() {
  for (uint32_t heldFor : {ERASE_MS - 1, ERASE_MS}) {
    PaintToy t;
    t.paint(1);
    t.press(6);
    t.now += heldFor;
    t.release(6);
    t.paint(2);
    if (heldFor < ERASE_MS) {
      checkPicture({{1, RED}, {2, RED}, {6, RED}}, t);
    } else {
      checkPicture({{1, RED}, {2, RED}}, t);
    }
  }
}

// Holds a Key until it is dark.
static void erase(uint8_t key, PaintToy &t) {
  t.press(key);
  t.wait(ERASE_MS);
  assertColor(OFF, t.key(key));
  t.release(key);
  t.settle();
}

void test_erasing_a_key_keeps_the_brush() {
  for (uint8_t place = 0; place < PAINT_COLORS; place++) {
    PaintToy t;
    t.paint(1, place + 1);
    t.paint(2);
    erase(2, t);  // had the color of the Brush, so the press stepped on
    erase(3, t);  // was dark
    t.paint(4);
    checkPicture({{1, place}, {4, place}}, t);
  }
}

void test_several_held_keys_go_dark_each_at_its_own_time() {
  PaintToy t;
  t.paint(9);
  t.press(1);
  t.wait(100);
  t.press(2);
  t.wait(200);
  t.press(6);
  t.wait(199);
  checkPicture({{1, RED}, {2, RED}, {6, RED}, {9, RED}}, t);
  t.wait(1);
  checkPicture({{2, RED}, {6, RED}, {9, RED}}, t);
  t.wait(100);
  checkPicture({{6, RED}, {9, RED}}, t);
  t.release(6);  // too early
  t.wait(1000);
  checkPicture({{6, RED}, {9, RED}}, t);
}

void test_erasing_several_keys_at_once_keeps_the_brush() {
  for (bool isUpdatedLate : {true, false}) {
    PaintToy t;
    for (uint8_t key : {1, 2, 5, 6}) t.paint(key);
    for (uint8_t key : {5, 1, 2}) {  // each press changes the Brush or not
      t.press(key);
      if (!isUpdatedLate) t.wait(10);
    }
    t.wait(ERASE_MS);
    checkPicture({{6, RED}}, t);
    for (uint8_t key : {1, 2, 5}) t.release(key);
    t.settle();
    t.paint(10);
    checkPicture({{6, RED}, {10, RED}}, t);
  }
}

void test_color_chosen_while_another_key_is_erased_stays_the_brush() {
  PaintToy t;
  t.press(1);
  t.paint(2, 3);
  t.wait(ERASE_MS);
  checkPicture({{2, YELLOW}}, t);
  t.release(1);
  t.settle();
  t.paint(5);
  checkPicture({{2, YELLOW}, {5, YELLOW}}, t);
}

void test_bouncing_contact_does_not_interrupt_holding() {
  PaintToy t;
  t.press(6);
  for (uint8_t i = 0; i < 4; i++) {
    t.wait(3);
    t.release(6);
    t.wait(3);
    t.press(6);
  }
  t.wait(ERASE_MS - 24 - 1);
  checkPicture({{6, RED}}, t);
  t.wait(1);
  checkPicture({}, t);
}

// Chooses a Mode in the Menu.
static void choose(uint8_t mode, HandheldToy &t) {
  t.openMenu();
  t.settle();
  t.tap(mode - 1);
  t.settle();
}

void test_picture_stays_while_other_modes_are_played() {
  PaintToy t;
  t.paint(1, 2);
  t.paint(6, 5);
  for (uint8_t mode = 1; mode < PAINT; mode++) {
    choose(mode, t);
    t.wait(1000);
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      t.tap(key);
      t.wait(100);
    }
    choose(PAINT, t);
    checkPicture({{1, ORANGE}, {6, BLUE}}, t);
  }
}

void test_brush_is_red_whenever_paint_starts() {
  PaintToy t;
  t.paint(1, 5);
  choose(1, t);
  choose(PAINT, t);
  t.paint(2);
  checkPicture({{1, TURQUOISE}, {2, RED}}, t);
}

// Starts Paint with this in the Settings as its Picture.
static void startWith(const Picture &picture, PaintToy &t) {
  Settings saved = {PAINT, Toy::NO_BRIGHTNESS, {}, picture};
  t.toy.start(t.now, saved);
}

void test_paint_shows_the_picture_of_the_settings() {
  PaintToy t;
  t.paint(15);
  startWith({{8, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0, 7, 0}}, t);
  checkPicture({{0, WHITE_PAINT}, {2, RED}, {4, ORANGE}, {6, YELLOW},
                {8, GREEN}, {10, TURQUOISE}, {12, BLUE}, {14, VIOLET}}, t);
}

void test_colors_that_do_not_exist_are_dark() {
  PaintToy t;
  startWith({{1, 9, 10, 255, 128}}, t);
  checkPicture({{0, RED}}, t);
  t.paint(1);  // like any other dark Key
  checkPicture({{0, RED}, {1, RED}}, t);
}

void test_picture_requests_no_save() {
  PaintToy t;
  Settings toSave;
  t.paint(1, 2);
  t.wait(60000);
  t.openMenu();
  t.wait(Toy::MENU_TIMEOUT_MS);
  checkPicture({{1, ORANGE}}, t);
  TEST_ASSERT_FALSE(t.toy.takeSaveRequest(toSave));
}

void test_opening_the_menu_leaves_the_corners_as_they_were() {
  uint8_t order[] = {0, 3, 12, 15};
  do {
    PaintToy t;
    t.paint(0, 2);
    t.paint(15, 7);
    t.paint(6);  // so that the Brush is not red
    for (uint8_t corner : order) {
      t.press(corner);
      t.wait(100);
    }
    TEST_ASSERT_TRUE(t.showsMenu());
    t.releaseCorners();
    t.wait(Toy::MENU_TIMEOUT_MS);
    checkPicture({{0, ORANGE}, {6, WHITE_PAINT}, {15, WHITE_PAINT}}, t);
  } while (std::next_permutation(order, order + 4));
}

void test_cancelling_the_menu_leaves_the_corners_as_they_were() {
  PaintToy t;
  t.paint(3, 4);
  t.openMenu();
  t.settle();
  t.pressCorners();
  checkPicture({{3, GREEN}}, t);
  t.settle();
  t.releaseCorners();
  t.wait(1000);
  checkPicture({{3, GREEN}}, t);
}

void test_keys_painted_while_the_menu_opens_keep_their_colors() {
  PaintToy t;
  t.press(0);
  t.press(3);
  t.paint(5);
  t.paint(6, 2);
  t.press(12);
  t.press(15);
  t.settle();
  t.releaseCorners();
  t.wait(Toy::MENU_TIMEOUT_MS);
  checkPicture({{5, RED}, {6, ORANGE}}, t);
}

void test_earlier_presses_of_corners_still_count_when_the_menu_opens() {
  PaintToy t;
  t.press(0);
  t.press(3);
  t.press(12);
  t.settle();
  t.release(12);
  t.settle();  // which was a press of its own
  t.press(12);
  t.press(15);
  t.settle();
  t.releaseCorners();
  t.wait(Toy::MENU_TIMEOUT_MS);
  checkPicture({{12, RED}}, t);
}

void test_corners_held_since_before_paint_started_stay_as_they_were() {
  PaintToy t;
  t.paint(0);
  t.openMenu();
  t.settle();
  t.pressCorners();  // cancels it, and only the last corner is let go
  t.settle();
  t.release(15);
  t.settle();
  checkPicture({{0, RED}}, t);
  t.press(15);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.releaseCorners();
  t.wait(Toy::MENU_TIMEOUT_MS + Toy::DEBOUNCE_MS);
  checkPicture({{0, RED}}, t);
}

void test_key_that_chose_paint_does_not_paint() {
  PaintToy t;
  t.paint(5);
  t.openMenu();
  t.press(PAINT - 1);
  checkPicture({{5, RED}}, t);
  t.wait(5000);
  checkPicture({{5, RED}}, t);
  t.release(PAINT - 1);
  t.settle();
  checkPicture({{5, RED}}, t);
  t.press(PAINT - 1);
  checkPicture({{5, RED}, {PAINT - 1, RED}}, t);
}

void test_press_that_wakes_the_toy_does_not_paint() {
  PaintToy t;
  t.toy.turnOnSleep();
  t.paint(5, 2);
  t.wait(60 * 60 * 1000);
  TEST_ASSERT_TRUE(t.toy.isAsleep());
  t.paint(6);
  checkPicture({{5, ORANGE}}, t);
  t.paint(6);
  checkPicture({{5, ORANGE}, {6, ORANGE}}, t);
}

// How long a single Key is held until the Picture flickers, and until it is
// cleared.
static const uint32_t FLICKER_MS = 2000;
static const uint32_t CLEAR_MS = 3000;

// A Picture with all eight colors, and a dark Key at the end.
static const Picture COLORFUL = {
    {1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 0}};
static const uint8_t DARK_KEY = 15;

// Checks for COLORFUL, but with one more Key that is dark.
static void checkColorful(uint8_t darkKey, const HandheldToy &t) {
  for (uint8_t key = 0; key < DARK_KEY; key++) {
    const Color painted = paintColor(COLORFUL.keys[key] - 1);
    assertColor(key == darkKey ? OFF : painted, t.key(key));
  }
  assertColor(OFF, t.key(DARK_KEY));
}

void test_holding_a_single_key_clears_the_picture() {
  for (uint32_t startTime : {0u, 0u - 2500}) {  // the clock wraps, or not
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      PaintToy t(startTime);
      startWith(COLORFUL, t);
      t.press(key);
      t.wait(ERASE_MS);
      for (uint32_t elapsed = ERASE_MS; elapsed < FLICKER_MS; elapsed += 10) {
        checkColorful(key, t);
        t.wait(10);
      }
      t.wait(CLEAR_MS - FLICKER_MS - 1);
      TEST_ASSERT_FALSE(t.isDark());
      t.wait(1);
      t.waitInTheDark(2000);  // while it is still held
      t.release(key);
      t.waitInTheDark(5000);
      t.press(1);
      checkPicture({{1, RED}}, t);
    }
  }
}

void test_picture_flickers_before_it_is_cleared() {
  // As far apart as two colors have to be.
  static const double CLEARLY_VISIBLE = 7;
  PaintToy t;
  startWith(COLORFUL, t);
  t.press(DARK_KEY);
  t.wait(FLICKER_MS - 1);
  checkColorful(DARK_KEY, t);
  uint8_t changes = 0;
  uint32_t changedAt = 0;
  bool wasDimmed = false;
  for (uint32_t elapsed = 0; elapsed < CLEAR_MS - FLICKER_MS; elapsed++) {
    t.wait(1);
    const bool isDimmed = t.key(0) != paintColor(RED);
    if (elapsed == 0) TEST_ASSERT_TRUE(isDimmed);  // warns at once
    if (isDimmed != wasDimmed) {
      // Calm enough to look at.
      if (changes > 0) TEST_ASSERT_TRUE(elapsed - changedAt >= 100);
      changes++;
      changedAt = elapsed;
    }
    wasDimmed = isDimmed;
    if (!isDimmed) {
      checkColorful(DARK_KEY, t);
      continue;
    }
    for (uint8_t key = 0; key < PAINT_COLORS; key++) {
      TEST_ASSERT_TRUE(t.key(key) != OFF);  // still shows what will be lost
      const Color dim = dimmed(t.key(key), 0.1);  // at the lowest Brightness
      const Color lit = dimmed(paintColor(key), 0.1);
      TEST_ASSERT_TRUE(perceivedDistance(dim, lit) > CLEARLY_VISIBLE);
    }
  }
  TEST_ASSERT_TRUE(changes >= 5);
  TEST_ASSERT_TRUE(changes <= 8);
}

void test_clearing_does_not_depend_on_how_often_the_toy_updates() {
  PaintToy often;
  startWith(COLORFUL, often);
  often.press(3);
  for (uint32_t elapsed = 0; elapsed < CLEAR_MS + 500; elapsed += 5) {
    PaintToy once;
    startWith(COLORFUL, once);
    once.press(3);
    once.wait(elapsed);
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      assertColor(often.key(key), once.key(key));
    }
    often.wait(5);
  }
}

void test_letting_go_before_the_end_keeps_the_picture() {
  for (uint32_t heldFor : {ERASE_MS, FLICKER_MS, FLICKER_MS + 400,
                           CLEAR_MS - 1}) {
    for (bool isUpdatedLate : {true, false}) {
      PaintToy t;
      startWith(COLORFUL, t);
      t.press(6);
      t.now += heldFor;
      if (!isUpdatedLate) t.wait(0);
      t.release(6);
      for (uint32_t elapsed = 0; elapsed < 2 * CLEAR_MS; elapsed += 50) {
        checkColorful(6, t);  // without flickering, at once
        t.wait(50);
      }
    }
  }
}

void test_release_that_comes_late_does_not_undo_clearing() {
  PaintToy t;
  startWith(COLORFUL, t);
  t.press(6);
  t.now += CLEAR_MS;
  t.release(6);
  t.waitInTheDark(1000);
}

void test_pressing_another_key_keeps_a_hold_from_clearing() {
  for (uint32_t time : {0u, 100u, ERASE_MS, FLICKER_MS, FLICKER_MS + 400,
                        CLEAR_MS - 1}) {
    for (uint8_t released : {6, 9, 255}) {  // either one, or none
      PaintToy t;
      startWith(COLORFUL, t);
      t.press(6);
      t.now += time;  // without an update
      t.press(9);
      t.settle();
      if (released != 255) t.release(released);
      t.wait(ERASE_MS);
      for (uint32_t elapsed = 0; elapsed < 2 * CLEAR_MS; elapsed += 50) {
        t.wait(50);
        assertColor(OFF, t.key(6 == released ? 9 : 6));
        assertColor(paintColor(RED), t.key(0));  // neither gone nor flickering
      }
    }
  }
}

void test_press_after_a_late_clear_paints_the_cleared_picture() {
  PaintToy t;
  startWith(COLORFUL, t);
  t.press(6);
  t.now += CLEAR_MS;
  t.press(9);
  checkPicture({{9, RED}}, t);
  t.wait(ERASE_MS);
  t.waitInTheDark(1000);
}

void test_clearing_keeps_the_brush_and_works_again() {
  PaintToy t;
  t.paint(1, 4);
  for (uint8_t i = 0; i < 3; i++) {
    t.press(1);  // steps the Brush on
    t.wait(CLEAR_MS);
    t.waitInTheDark(100);
    t.release(1);
    t.settle();
    t.paint(1);
    t.paint(2);
    checkPicture({{1, GREEN}, {2, GREEN}}, t);
  }
}

void test_keys_held_since_before_paint_started_neither_erase_nor_clear() {
  for (bool isChosen : {true, false}) {
    PaintToy t;
    startWith(COLORFUL, t);
    t.openMenu();
    t.settle();
    if (isChosen) {
      t.press(PAINT - 1);
    } else {
      t.pressCorners();
      t.settle();
      for (uint8_t corner : {3, 12, 15}) t.release(corner);
    }
    for (uint32_t elapsed = 0; elapsed < 2 * CLEAR_MS; elapsed += 50) {
      checkColorful(DARK_KEY, t);
      t.wait(50);
    }
  }
}

void test_picture_is_the_same_after_sleep() {
  PaintToy t;
  t.toy.turnOnSleep();
  startWith(COLORFUL, t);
  for (uint32_t elapsed = 0; elapsed < 10 * 60 * 1000; elapsed += 1000) {
    TEST_ASSERT_EQUAL_FLOAT(1, t.toy.brightness());
    t.wait(1000);
    checkColorful(DARK_KEY, t);
  }
  t.wait(60 * 60 * 1000);
  TEST_ASSERT_TRUE(t.toy.isAsleep());
  t.paint(6);
  TEST_ASSERT_EQUAL_FLOAT(1, t.toy.brightness());
  checkColorful(DARK_KEY, t);
}

void test_press_that_wakes_the_toy_neither_erases_nor_clears() {
  PaintToy t;
  t.toy.turnOnSleep();
  startWith(COLORFUL, t);
  t.wait(60 * 60 * 1000);
  TEST_ASSERT_TRUE(t.toy.isAsleep());
  t.press(6);
  for (uint32_t elapsed = 0; elapsed < 2 * CLEAR_MS; elapsed += 50) {
    checkColorful(DARK_KEY, t);
    t.wait(50);
  }
  t.release(6);
  t.settle();
  checkColorful(DARK_KEY, t);
  t.press(6);
  t.wait(CLEAR_MS);
  TEST_ASSERT_TRUE(t.isDark());
}

void test_key_held_into_sleep_is_done_when_it_is_released() {
  // While the lights fade, while the toy is asleep, and after waking it.
  for (uint32_t released : {1000u, 60u * 1000, 0u}) {
    PaintToy t;
    t.toy.turnOnSleep();
    startWith(COLORFUL, t);
    t.press(6);
    t.press(9);  // so that nothing is cleared
    while (t.toy.brightness() == 1) t.wait(100);
    t.wait(released);
    if (released) t.release(6);
    if (released) t.release(9);
    t.wait(60 * 60 * 1000);
    t.press(1);  // wakes the toy
    if (!released) t.release(6);
    if (!released) t.release(9);
    t.settle();
    t.release(1);
    t.settle();
    assertColor(paintColor(ORANGE), t.key(1));
    t.press(1);  // the only one held now
    t.wait(CLEAR_MS - 1);
    TEST_ASSERT_FALSE(t.isDark());
    t.wait(1);
    TEST_ASSERT_TRUE(t.isDark());
  }
}

static const uint32_t COLOR_STEP_MS = 100;
static const uint32_t SHOWN_MS = 1000;

// Presses the corners that are not down yet, so that the Menu opens, and lets
// it close by itself.
static void openMenuWith(std::initializer_list<uint8_t> corners, PaintToy &t) {
  for (uint8_t corner : corners) t.press(corner);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.settle();
  t.releaseCorners();
  t.wait(Toy::MENU_TIMEOUT_MS + Toy::DEBOUNCE_MS);
}

void test_opening_the_menu_undoes_what_holding_a_corner_did() {
  // Erased, flickering, cleared just now, also without an update, or long ago.
  for (uint32_t heldFor : {ERASE_MS, FLICKER_MS, CLEAR_MS, 5 * CLEAR_MS}) {
    for (uint8_t corner : CORNERS) {
      PaintToy t;
      startWith(COLORFUL, t);
      t.press(corner);
      t.now += heldFor;
      for (uint8_t other : CORNERS) {
        if (other != corner) t.press(other);
      }
      TEST_ASSERT_TRUE(t.showsMenu());
      t.settle();
      t.releaseCorners();
      t.wait(Toy::MENU_TIMEOUT_MS);
      checkColorful(DARK_KEY, t);
    }
  }
}

void test_opening_the_menu_undoes_erasing_by_several_corners() {
  PaintToy t;
  startWith(COLORFUL, t);
  for (uint8_t corner : {0, 3, 12}) {
    t.press(corner);
    t.wait(ERASE_MS);
  }
  openMenuWith({15}, t);
  checkColorful(DARK_KEY, t);
}

void test_keys_painted_after_a_corner_cleared_the_picture_stay() {
  PaintToy t;
  startWith({{1, 2, 3, 4, 5, 6}}, t);
  t.press(0);
  t.wait(CLEAR_MS);
  t.paint(1, 3);
  erase(2, t);
  t.paint(9);
  t.paint(3, 2);  // a corner, which is then pressed again for the Menu
  openMenuWith({3, 12, 15}, t);
  checkPicture({{0, RED}, {1, YELLOW}, {3, GREEN}, {4, TURQUOISE}, {5, BLUE},
                {9, YELLOW}}, t);
}

void test_picture_stays_cleared_if_the_corner_was_released_before() {
  PaintToy t;
  startWith(COLORFUL, t);
  t.press(0);
  t.wait(CLEAR_MS);
  t.press(3);  // held from here on
  t.release(0);
  t.settle();
  openMenuWith({0, 12, 15}, t);
  t.wait(SHOWN_MS);
  TEST_ASSERT_TRUE(t.isDark());
}

void test_opening_the_menu_does_not_undo_clearing_by_another_key() {
  for (bool isCornerHeld : {true, false}) {
    PaintToy t;
    startWith(COLORFUL, t);
    if (isCornerHeld) {  // since before Paint started
      t.openMenu();
      t.settle();
      t.pressCorners();
      t.settle();
      for (uint8_t corner : {3, 12, 15}) t.release(corner);
      t.settle();
    }
    t.press(5);
    t.wait(CLEAR_MS);
    TEST_ASSERT_TRUE(t.isDark());
    for (uint8_t corner : CORNERS) {
      if (corner != 0 || !isCornerHeld) t.press(corner);
    }
    TEST_ASSERT_TRUE(t.showsMenu());
    t.settle();
    t.releaseCorners();
    t.wait(Toy::MENU_TIMEOUT_MS + Toy::DEBOUNCE_MS);
    t.wait(SHOWN_MS);
    TEST_ASSERT_TRUE(t.isDark());
  }
}

// Checks what is shown this long after Paint started with an empty Picture.
static void checkColorsShown(uint32_t elapsed, const HandheldToy &t) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const bool isLit = key < PAINT_COLORS && elapsed >= key * COLOR_STEP_MS &&
                       elapsed < SHOWN_MS;
    assertColor(isLit ? paintColor(key) : OFF, t.key(key));
  }
}

void test_empty_picture_shows_the_colors_one_after_another() {
  for (uint32_t startTime : {0u, 0xFFFFFE00u}) {  // wraps around after 512 ms
    PaintToy t(startTime);
    for (uint32_t elapsed = 0; elapsed < SHOWN_MS; elapsed++) {
      checkColorsShown(elapsed, t);
      t.wait(1);
    }
    t.waitInTheDark(5000);
  }
}

void test_colors_shown_do_not_depend_on_how_often_the_toy_updates() {
  for (uint32_t elapsed : {99u, 100u, 699u, 700u, 999u, 1000u, 60000u}) {
    PaintToy t(0xFFFFFF00u);
    t.wait(elapsed);
    checkColorsShown(elapsed, t);
  }
}

void test_first_press_ends_the_colors_and_paints() {
  for (uint32_t elapsed : {0u, 50u, 450u, 999u, 1000u, 5000u}) {
    for (uint8_t key : {0, 4, 7, 15}) {
      PaintToy t;
      t.now += elapsed;
      t.tap(key);
      checkPicture({{key, RED}}, t);
      for (uint32_t i = 0; i < 2 * SHOWN_MS; i++) {
        t.wait(1);
        checkPicture({{key, RED}}, t);
      }
    }
  }
}

void test_colors_are_shown_again_when_paint_starts_still_empty() {
  PaintToy t;
  t.wait(SHOWN_MS);
  t.openMenu();  // the presses for it do not stay in the Picture
  t.wait(Toy::MENU_TIMEOUT_MS);
  checkColorsShown(0, t);
  t.wait(SHOWN_MS - 1);
  checkColorsShown(SHOWN_MS - 1, t);
  t.openMenu();
  t.press(PAINT - 1);
  checkColorsShown(0, t);
  t.wait(SHOWN_MS);
  t.waitInTheDark(1000);
}

void test_no_colors_are_shown_if_the_picture_is_not_empty() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    PaintToy t;
    Picture picture = {};
    picture.keys[key] = 1;
    startWith(picture, t);
    for (uint32_t i = 0; i < SHOWN_MS; i++) {
      checkPicture({{key, RED}}, t);
      t.wait(1);
    }
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_presses_step_a_key_through_the_colors_and_start_over);
  RUN_TEST(test_colors_are_the_eight_in_their_order);
  RUN_TEST(test_colors_are_clearly_different_at_every_brightness);
  RUN_TEST(test_no_color_draws_more_current_than_white);
  RUN_TEST(test_painted_keys_keep_their_colors);
  RUN_TEST(test_next_key_gets_the_color_painted_last);
  RUN_TEST(test_painting_over_takes_the_color_painted_last);
  RUN_TEST(test_key_that_has_the_color_already_steps_on_however_it_got_it);
  RUN_TEST(test_several_held_keys_are_painted_each);
  RUN_TEST(test_key_goes_dark_after_it_was_held);
  RUN_TEST(test_erasing_does_not_depend_on_how_often_the_toy_updates);
  RUN_TEST(test_erasing_a_key_keeps_the_brush);
  RUN_TEST(test_several_held_keys_go_dark_each_at_its_own_time);
  RUN_TEST(test_erasing_several_keys_at_once_keeps_the_brush);
  RUN_TEST(test_color_chosen_while_another_key_is_erased_stays_the_brush);
  RUN_TEST(test_bouncing_contact_does_not_interrupt_holding);
  RUN_TEST(test_picture_stays_while_other_modes_are_played);
  RUN_TEST(test_brush_is_red_whenever_paint_starts);
  RUN_TEST(test_paint_shows_the_picture_of_the_settings);
  RUN_TEST(test_colors_that_do_not_exist_are_dark);
  RUN_TEST(test_picture_requests_no_save);
  RUN_TEST(test_opening_the_menu_leaves_the_corners_as_they_were);
  RUN_TEST(test_cancelling_the_menu_leaves_the_corners_as_they_were);
  RUN_TEST(test_keys_painted_while_the_menu_opens_keep_their_colors);
  RUN_TEST(test_earlier_presses_of_corners_still_count_when_the_menu_opens);
  RUN_TEST(test_corners_held_since_before_paint_started_stay_as_they_were);
  RUN_TEST(test_key_that_chose_paint_does_not_paint);
  RUN_TEST(test_press_that_wakes_the_toy_does_not_paint);
  RUN_TEST(test_holding_a_single_key_clears_the_picture);
  RUN_TEST(test_picture_flickers_before_it_is_cleared);
  RUN_TEST(test_clearing_does_not_depend_on_how_often_the_toy_updates);
  RUN_TEST(test_letting_go_before_the_end_keeps_the_picture);
  RUN_TEST(test_release_that_comes_late_does_not_undo_clearing);
  RUN_TEST(test_pressing_another_key_keeps_a_hold_from_clearing);
  RUN_TEST(test_press_after_a_late_clear_paints_the_cleared_picture);
  RUN_TEST(test_clearing_keeps_the_brush_and_works_again);
  RUN_TEST(test_keys_held_since_before_paint_started_neither_erase_nor_clear);
  RUN_TEST(test_picture_is_the_same_after_sleep);
  RUN_TEST(test_press_that_wakes_the_toy_neither_erases_nor_clears);
  RUN_TEST(test_key_held_into_sleep_is_done_when_it_is_released);
  RUN_TEST(test_opening_the_menu_undoes_what_holding_a_corner_did);
  RUN_TEST(test_opening_the_menu_undoes_erasing_by_several_corners);
  RUN_TEST(test_keys_painted_after_a_corner_cleared_the_picture_stay);
  RUN_TEST(test_picture_stays_cleared_if_the_corner_was_released_before);
  RUN_TEST(test_opening_the_menu_does_not_undo_clearing_by_another_key);
  RUN_TEST(test_empty_picture_shows_the_colors_one_after_another);
  RUN_TEST(test_colors_shown_do_not_depend_on_how_often_the_toy_updates);
  RUN_TEST(test_first_press_ends_the_colors_and_paints);
  RUN_TEST(test_colors_are_shown_again_when_paint_starts_still_empty);
  RUN_TEST(test_no_colors_are_shown_if_the_picture_is_not_empty);
  return UNITY_END();
}
