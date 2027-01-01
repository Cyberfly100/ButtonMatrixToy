#include <Fade.h>
#include <Simon.h>
#include <Snake.h>
#include <Spot.h>

#include <initializer_list>

#include "../HandheldToy.h"
#include "../PerceivedColor.h"
#include "../RunChecks.h"

void setUp() {}
void tearDown() {}

// The toy as it ships, powered on with Spot as the saved Mode.
struct SpotToy : HandheldToy {
  Fade fade;
  Snake snake;
  Simon simon;
  Spot spot;

  explicit SpotToy(uint32_t seed, uint32_t startTime = 0)
      : HandheldToy(4, seed, startTime) {
    modes[0] = &fade;
    modes[1] = &snake;
    modes[2] = &simon;
    modes[3] = &spot;
    toy.start(now, 4);
  }

  // The color that all Keys show, which this checks.
  Color commonColor() const {
    for (uint8_t i = 1; i < KEY_COUNT; i++) assertColor(key(0), key(i));
    return key(0);
  }
  // The only Key that shows a color, which this checks.
  uint8_t onlyKeyShowing(const Color &color) const {
    uint8_t found = KEY_COUNT;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (key(i) != color) continue;
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, found, "a second Target");
      found = i;
    }
    TEST_ASSERT_TRUE_MESSAGE(found != KEY_COUNT, "no Target");
    return found;
  }
};

// What the player learns from watching the toy until the choices appear.
struct Turn {
  Color target;
  uint8_t key;  // the one that shows the Target
};

// Watches from the dark pause before a Target until the choices appear.
static Turn watch(SpotToy &t) {
  for (uint16_t waited = 0; t.isDark(); waited++) {
    TEST_ASSERT_LESS_THAN_UINT16_MESSAGE(2000, waited, "no Target");
    t.wait(1);
  }
  const Color target = t.commonColor();
  t.wait(1000);
  TEST_ASSERT_TRUE_MESSAGE(t.isDark(), "no dark gap");
  t.wait(500);
  return {target, t.onlyKeyShowing(target)};
}

void test_target_shows_for_a_second_after_a_dark_pause_of_one_second() {
  SpotToy t(1, 0xFFFFFE00u);  // the clock wraps around after 512 ms
  t.waitInTheDark(999);
  t.wait(1);
  const Color target = t.commonColor();
  rainbowPosition(target);  // which checks that it is lit
  for (uint16_t i = 0; i < 999; i++) {
    t.wait(1);
    assertColor(target, t.commonColor());
  }
  t.wait(1);
  t.waitInTheDark(499);
  t.wait(1);
  t.onlyKeyShowing(target);
}

void test_every_target_and_every_position_comes_up() {
  bool targets[RAINBOW_LENGTH] = {};
  uint16_t positions[KEY_COUNT] = {};
  for (uint32_t seed = 0; seed < 3200; seed++) {
    SpotToy t(seed);
    t.wait(1000);
    const Color target = t.commonColor();
    targets[rainbowPosition(target)] = true;
    t.wait(1500);
    positions[t.onlyKeyShowing(target)]++;
  }
  for (bool seen : targets) TEST_ASSERT_TRUE(seen);
  for (uint16_t count : positions) TEST_ASSERT_UINT16_WITHIN(60, 200, count);
}

// Checks that the wrong colors lie within a range of distances from the Target,
// and at least three of them on each side of it.
static void checkWrongColors(const SpotToy &t, const Turn &turn, double nearest,
                             double farthest) {
  uint8_t before = 0;
  uint8_t after = 0;
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    if (i == turn.key) continue;
    const double distance = perceivedDistance(turn.target, t.key(i));
    TEST_ASSERT_TRUE_MESSAGE(distance > nearest - 0.001, "too similar");
    TEST_ASSERT_TRUE_MESSAGE(distance < farthest + 0.001, "too different");
    (stepsAlongRainbow(turn.target, t.key(i)) < 0 ? before : after)++;
  }
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(3, before, "side before");
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(3, after, "side after");
}

void test_first_wrong_colors_are_25_to_50_away_on_both_sides() {
  for (uint32_t seed = 0; seed < 1000; seed++) {
    SpotToy t(seed);
    t.wait(1000);
    const Color target = t.commonColor();
    t.wait(1500);
    checkWrongColors(t, {target, t.onlyKeyShowing(target)}, 25, 50);
  }
}

// Presses the Target, and waits until the next one is due.
static void find(SpotToy &t, const Turn &turn) {
  t.tap(turn.key);
  t.wait(1000);
}

void test_wrong_colors_get_closer_by_7_percent_down_to_5_to_10() {
  // 25 shortened by 7% for each Target found. The farthest is twice as far.
  static const double NEAREST[] = {
      25,      23.25,   21.6225, 20.1089, 18.7013, 17.3922, 16.1747, 15.0425,
      13.9895, 13.0103, 12.0995, 11.2526, 10.4649, 9.7324,  9.0511,  8.4175,
      7.8283,  7.2803,  6.7707,  6.2967,  5.8560,  5.4460,  5.0648};
  for (uint32_t seed = 0; seed < 100; seed++) {
    SpotToy t(seed);
    for (uint8_t found = 0; found < 32; found++) {
      const Turn turn = watch(t);
      const double nearest = found < 23 ? NEAREST[found] : 5;
      checkWrongColors(t, turn, nearest, 2 * nearest);
      find(t, turn);
    }
  }
}

void test_wrong_colors_use_the_whole_range() {
  double nearest = 100;
  double farthest = 0;
  for (uint32_t seed = 0; seed < 100; seed++) {
    SpotToy t(seed);
    const Turn turn = watch(t);
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (i == turn.key) continue;
      const double distance = perceivedDistance(turn.target, t.key(i));
      nearest = fmin(nearest, distance);
      farthest = fmax(farthest, distance);
    }
  }
  TEST_ASSERT_TRUE(nearest < 26);
  TEST_ASSERT_TRUE(farthest > 49);
}

void test_each_target_is_at_least_25_away_from_the_previous_one() {
  double closest = 100;
  for (uint32_t seed = 0; seed < 100; seed++) {
    SpotToy t(seed);
    Turn previous = watch(t);
    for (uint8_t found = 1; found < 32; found++) {
      find(t, previous);
      const Turn turn = watch(t);
      const double distance = perceivedDistance(previous.target, turn.target);
      TEST_ASSERT_TRUE_MESSAGE(distance > 25 - 0.001, "too similar");
      closest = fmin(closest, distance);
      previous = turn;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(closest < 26, "farther than needed");
}

void test_finding_the_target_plays_a_green_ripple_from_its_key() {
  for (uint32_t seed = 0; seed < 100; seed++) {
    SpotToy t(seed, 0xFFFFF500u);  // the clock wraps during the ripple
    const Turn turn = watch(t);
    t.tap(turn.key);
    uint16_t litAt[KEY_COUNT] = {};
    uint8_t brightest[KEY_COUNT] = {};
    for (uint16_t elapsed = 1; elapsed < 500; elapsed++) {
      t.wait(1);
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        const Color color = t.key(i);
        if (color == OFF) continue;
        assertColor({0, color.g, 0}, color);
        if (litAt[i] == 0) litAt[i] = elapsed;
        if (color.g > brightest[i]) brightest[i] = color.g;
      }
    }
    for (uint8_t green : brightest) {
      TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(200, green, "not reached");
    }
    checkSpreading(litAt, turn.key);
  }
}

void test_next_target_shows_half_a_second_after_the_ripple() {
  SpotToy t(1);
  t.tap(watch(t).key);
  t.wait(480);
  TEST_ASSERT_FALSE(t.isDark());
  t.wait(20);
  t.waitInTheDark(499);
  t.wait(1);
  const Color target = t.commonColor();
  rainbowPosition(target);
  t.wait(999);
  assertColor(target, t.commonColor());
  t.wait(1);
  t.waitInTheDark(499);
  t.wait(1);
  t.onlyKeyShowing(target);
}

void test_choosing_has_no_time_limit() {
  SpotToy t(1);
  const Turn turn = watch(t);
  const Frame choices = t.toy.frame();
  t.wait(100000);
  t.wait(3600000);
  for (uint8_t i = 0; i < KEY_COUNT; i++) assertColor(choices.keys[i], t.key(i));
  find(t, turn);
  watch(t);
}

void test_press_counts_before_an_update_has_shown_the_choices() {
  SpotToy ahead(1);
  const Turn turn = watch(ahead);
  SpotToy t(1);
  t.wait(2499);
  TEST_ASSERT_TRUE(t.isDark());
  t.now++;
  t.press(turn.key);
  t.wait(250);
  TEST_ASSERT_FALSE(t.isDark());  // in the ripple
  t.wait(750);
  watch(t);
}

static uint8_t otherKey(uint8_t key) { return (key + 1) % KEY_COUNT; }

// Finds this many Targets, and returns the turn after them.
static Turn playTo(SpotToy &t, uint8_t found) {
  for (uint8_t i = 0; i < found; i++) find(t, watch(t));
  return watch(t);
}

// Plays a Run that ends in a Mistake after this many Targets, and waits until
// the toy has finished showing it.
static void playToScore(SpotToy &t, uint8_t score) {
  t.tap(otherKey(playTo(t, score).key));
  t.wait(MISTAKE_DISPLAY_MS);
}

// Finds all 32 Targets, and returns the Key of the last one.
static uint8_t playToTheEnd(SpotToy &t) {
  const Turn last = playTo(t, 31);
  t.tap(last.key);
  return last.key;
}

// Checks that a Run starts right now, at the easiest range, and leaves it at
// its first choice.
static Turn checkNewRun(SpotToy &t) {
  t.waitInTheDark(999);
  t.wait(1);
  TEST_ASSERT_FALSE(t.isDark());
  const Turn turn = watch(t);
  checkWrongColors(t, turn, 25, 50);
  return turn;
}

void test_every_wrong_key_is_a_mistake_and_the_target_blinks() {
  for (uint8_t i = 1; i < KEY_COUNT; i++) {
    SpotToy t(i);
    const Turn turn = watch(t);
    t.tap((turn.key + i) % KEY_COUNT);
    checkMistakeDisplay(t, turn.key, turn.target);
  }
}

void test_mistake_later_in_the_run_blinks_the_latest_target() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    SpotToy t(seed, 0xFFFFC000u);  // the clock wraps during the display
    const Turn turn = playTo(t, 5);
    t.tap(otherKey(turn.key));
    checkMistakeDisplay(t, turn.key, turn.target);
  }
}

void test_score_of_0_shows_only_the_pulse() {
  SpotToy t(1);
  playToScore(t, 0);
  checkPulseFrom(t, 0);
}

void test_scores_from_1_light_that_many_keys_and_the_rest_pulse() {
  for (uint8_t score : {1, 5, 15}) {
    SpotToy t(score);
    playToScore(t, score);
    checkPulseFrom(t, score);
  }
}

void test_scores_from_16_show_how_far_they_are_above_16_in_white() {
  for (uint8_t score : {16, 17, 24, 31}) {
    SpotToy t(score);
    playToScore(t, score);
    checkWhiteKeys(t, score - 16);
  }
}

void test_finding_32_targets_plays_a_rainbow_and_shows_the_score() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    SpotToy t(seed);
    checkCelebration(t, playToTheEnd(t));
    t.wait(1);
    checkWhiteKeys(t, 16);
  }
}

void test_any_key_starts_a_new_run_while_waiting() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    SpotToy t(key);
    playToScore(t, 3);
    t.wait(3600000);
    t.tap(key);
    find(t, checkNewRun(t));
    playToScore(t, 1);
    checkPulseFrom(t, 2);  // the score of this Run only
  }
}

void test_any_key_starts_a_new_run_after_32_targets() {
  SpotToy t(1);
  playToTheEnd(t);
  t.wait(CELEBRATION_MS);
  t.tap(7);
  checkNewRun(t);
}

void test_presses_during_pauses_target_and_ripple_are_ignored() {
  SpotToy t(1);
  SpotToy untouched(1);
  // Never up to the very end of a phase that leads to a choice, as the last
  // presses take effect after settling.
  checkPressesIgnored(t, untouched, 2500 - Toy::DEBOUNCE_MS);
  SpotToy ahead(1);
  const Turn turn = watch(ahead);
  for (SpotToy *toy : {&t, &untouched}) {
    toy->wait(100);
    toy->tap(turn.key);
  }
  checkPressesIgnored(t, untouched, 1000 + 1500 - Toy::DEBOUNCE_MS);
  t.wait(100);
  untouched.wait(100);
  assertSameFrame(untouched, t);
  TEST_ASSERT_FALSE(t.isDark());
}

void test_presses_during_the_mistake_display_are_ignored() {
  SpotToy t(1);
  SpotToy untouched(1);
  for (SpotToy *toy : {&t, &untouched}) toy->tap(otherKey(watch(*toy).key));
  checkPressesIgnored(t, untouched, MISTAKE_DISPLAY_MS - Toy::DEBOUNCE_MS);
  t.settle();
  checkPulseFrom(t, 0);
}

void test_presses_during_the_celebration_are_ignored() {
  SpotToy t(1);
  SpotToy untouched(1);
  playToTheEnd(t);
  playToTheEnd(untouched);
  checkPressesIgnored(t, untouched, CELEBRATION_MS - Toy::DEBOUNCE_MS);
  t.settle();
  checkWhiteKeys(t, 16);
}

void test_late_updates_do_not_delay_the_choices() {
  SpotToy t(1);
  SpotToy late(1);
  t.wait(2500);
  late.wait(1700);
  late.wait(800);
  assertSameFrame(t, late);
  TEST_ASSERT_FALSE(t.isDark());
}

// Opens the Menu with the corners and chooses Spot, which has to start afresh.
static void checkMenuAndNewRun(SpotToy &t) {
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(50);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(3);  // a corner, so it chooses once its release has settled
  t.settle();
  checkNewRun(t);
}

void test_corners_open_the_menu_in_every_phase_and_spot_starts_afresh() {
  // How long after finding the third Target, by phase.
  static const uint16_t AFTER_FINDING[] = {
      200,   // in the ripple
      700,   // in the pause after it
      1500,  // showing the Target
      2200,  // in the dark gap
  };
  for (uint16_t elapsed : AFTER_FINDING) {
    SpotToy t(1);
    t.tap(playTo(t, 2).key);
    t.wait(elapsed - 2 * Toy::DEBOUNCE_MS);
    checkMenuAndNewRun(t);
  }

  SpotToy t(1);
  t.wait(300);  // in the opening pause
  checkMenuAndNewRun(t);

  SpotToy choosing(1);
  playTo(choosing, 3);
  checkMenuAndNewRun(choosing);

  SpotToy mistaken(1);
  mistaken.tap(otherKey(playTo(mistaken, 3).key));
  mistaken.wait(600);
  checkMenuAndNewRun(mistaken);

  SpotToy celebrating(1);
  playToTheEnd(celebrating);
  celebrating.wait(1000);
  checkMenuAndNewRun(celebrating);

  SpotToy waiting(1);
  playToScore(waiting, 3);
  checkMenuAndNewRun(waiting);
}

void test_spot_starts_afresh_after_the_menu_is_cancelled() {
  SpotToy t(1);
  playTo(t, 5);
  t.openMenu();
  t.settle();
  t.pressCorners();
  checkNewRun(t);
}

// The reference values were calculated separately.
void test_the_distance_used_by_these_tests_is_right() {
  double closest = 100;
  double farthest = 0;
  // Evenly spaced positions: 0, 32, 64, 96, 128, 159, 191 and 223.
  static const Color EVEN[] = {{0, 255, 0},  {96, 159, 0}, {192, 63, 0},
                               {222, 0, 33}, {126, 0, 129}, {33, 0, 222},
                               {0, 63, 192}, {0, 159, 96}};
  for (uint8_t i = 0; i < 8; i++) {
    const double distance = perceivedDistance(EVEN[i], EVEN[(i + 1) % 8]);
    closest = fmin(closest, distance);
    farthest = fmax(farthest, distance);
  }
  TEST_ASSERT_TRUE(fabs(closest - 14.7) < 0.1);
  TEST_ASSERT_TRUE(fabs(farthest - 24.5) < 0.1);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_target_shows_for_a_second_after_a_dark_pause_of_one_second);
  RUN_TEST(test_every_target_and_every_position_comes_up);
  RUN_TEST(test_first_wrong_colors_are_25_to_50_away_on_both_sides);
  RUN_TEST(test_wrong_colors_get_closer_by_7_percent_down_to_5_to_10);
  RUN_TEST(test_wrong_colors_use_the_whole_range);
  RUN_TEST(test_each_target_is_at_least_25_away_from_the_previous_one);
  RUN_TEST(test_finding_the_target_plays_a_green_ripple_from_its_key);
  RUN_TEST(test_next_target_shows_half_a_second_after_the_ripple);
  RUN_TEST(test_choosing_has_no_time_limit);
  RUN_TEST(test_press_counts_before_an_update_has_shown_the_choices);
  RUN_TEST(test_every_wrong_key_is_a_mistake_and_the_target_blinks);
  RUN_TEST(test_mistake_later_in_the_run_blinks_the_latest_target);
  RUN_TEST(test_score_of_0_shows_only_the_pulse);
  RUN_TEST(test_scores_from_1_light_that_many_keys_and_the_rest_pulse);
  RUN_TEST(test_scores_from_16_show_how_far_they_are_above_16_in_white);
  RUN_TEST(test_finding_32_targets_plays_a_rainbow_and_shows_the_score);
  RUN_TEST(test_any_key_starts_a_new_run_while_waiting);
  RUN_TEST(test_any_key_starts_a_new_run_after_32_targets);
  RUN_TEST(test_presses_during_pauses_target_and_ripple_are_ignored);
  RUN_TEST(test_presses_during_the_mistake_display_are_ignored);
  RUN_TEST(test_presses_during_the_celebration_are_ignored);
  RUN_TEST(test_late_updates_do_not_delay_the_choices);
  RUN_TEST(test_corners_open_the_menu_in_every_phase_and_spot_starts_afresh);
  RUN_TEST(test_spot_starts_afresh_after_the_menu_is_cancelled);
  RUN_TEST(test_the_distance_used_by_these_tests_is_right);
  return UNITY_END();
}
