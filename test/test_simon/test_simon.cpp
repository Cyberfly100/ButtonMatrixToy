#include "../RunChecks.h"
#include "../SimonToy.h"

void setUp() {}
void tearDown() {}

// Checks that a Run starts right now, and returns the only Key of its Sequence.
static uint8_t checkNewRun(SimonToy &t) {
  t.waitInTheDark(1000);
  const uint32_t litAt = t.now;
  const Keys seen = t.watch(1);
  TEST_ASSERT_UINT32_WITHIN(3, 480, t.now - litAt);  // at the first speed
  t.waitInTheDark(700);  // in Recall, so there is no second Key
  return seen[0];
}

void test_first_key_lights_after_a_dark_pause_of_one_second() {
  SimonToy t(1, 0xFFFFFE00u);  // the clock wraps around after 512 ms
  t.waitInTheDark(1000);
  t.wait(10);
  t.litKey();
}

void test_key_fades_in_and_out_in_its_color_for_80_percent_of_the_step() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    SimonToy t(seed);
    t.wait(1000 + 240);
    const uint8_t key = t.litKey();
    assertColor(GRADIENT[key], t.key(key));

    SimonToy again(seed);
    again.wait(1000);
    uint16_t previous = 0;
    for (uint16_t elapsed = 1; elapsed < 480; elapsed++) {
      again.wait(1);
      const Color color = again.key(key);
      const uint16_t sum = color.r + color.g + color.b;
      if (elapsed <= 240) {
        TEST_ASSERT_GREATER_OR_EQUAL_UINT16(previous, sum);
      } else {
        TEST_ASSERT_LESS_OR_EQUAL_UINT16(previous, sum);
      }
      TEST_ASSERT_UINT16_WITHIN_MESSAGE(8, previous, sum, "an abrupt change");
      if (elapsed > 5 && elapsed < 475) {
        TEST_ASSERT_EQUAL_UINT8(key, again.litKey());
      }
      previous = sum;
    }
    again.wait(1);
    again.waitInTheDark(1000);  // in Recall
  }
}

void test_sequence_keeps_its_keys_and_grows_by_one_up_to_32() {
  for (uint32_t seed = 0; seed < 10; seed++) {
    SimonToy t(seed);
    Keys known;
    for (uint8_t length = 1; length <= 32; length++) {
      const Keys seen = t.watch(length);
      for (uint8_t i = 0; i < known.size(); i++) {
        TEST_ASSERT_EQUAL_UINT8(known[i], seen[i]);
      }
      t.waitInTheDark(300);  // no further Key
      known = seen;
      if (length < 32) t.recall(seen);
    }
  }
}

// Goes through every speed, including the fastest.
void test_presses_count_as_soon_as_the_last_key_is_dark_but_not_before() {
  SimonToy t(1);
  SimonToy ahead(1);  // shows when the last Key goes dark
  for (uint8_t length = 1; length <= 32; length++) {
    const Keys sequence = ahead.watch(length);
    t.wait(ahead.now - t.now - 1);
    TEST_ASSERT_EQUAL_UINT8(sequence.back(), t.litKey());
    t.tap(otherKey(sequence[0]));
    TEST_ASSERT_EQUAL_UINT8(sequence.back(), t.litKey());
    t.wait(1);
    TEST_ASSERT_TRUE(t.isDark());
    for (uint8_t correct : sequence) {
      t.pressCorrectly(correct);
      ahead.pressCorrectly(correct);
    }
  }
}

void test_presses_count_before_an_update_has_shown_the_end_of_playback() {
  const uint8_t key = SimonToy(1).watch(1)[0];
  SimonToy t(1);
  t.wait(1479);
  TEST_ASSERT_EQUAL_UINT8(key, t.litKey());
  t.now++;
  t.press(key);
  assertColor(GRADIENT[key], t.key(key));
}

void test_completed_sequence_plays_a_green_ripple_from_the_last_key() {
  bool completed[KEY_COUNT] = {};
  for (uint32_t seed = 0; seed < 200; seed++) {
    SimonToy t(seed, 0xFFFFF900u);  // the clock wraps during the ripple
    const uint8_t last = t.watch(1)[0];
    completed[last] = true;
    t.tap(last);
    assertColor(GRADIENT[last], t.key(last));
    TEST_ASSERT_EQUAL_UINT8(last, t.litKey());
    checkGreenRipple(t, last, 300);
  }
  for (bool key : completed) TEST_ASSERT_TRUE(key);
}

void test_next_playback_starts_half_a_second_after_the_ripple() {
  SimonToy t(1);
  const uint8_t key = t.watch(1)[0];
  t.tap(key);
  t.wait(480);
  TEST_ASSERT_FALSE(t.isDark());
  t.wait(20);
  t.waitInTheDark(500);
  t.wait(10);
  TEST_ASSERT_EQUAL_UINT8(key, t.litKey());
}

void test_playback_speeds_up_by_5_percent_per_key_down_to_250_ms() {
  // 600 ms, shortened by 5% for each added Key.
  static const uint16_t STEP_MS[] = {600, 570, 542, 514, 489, 464, 441,
                                     419, 398, 378, 359, 341, 324, 308,
                                     293, 278, 264, 251, 250};
  SimonToy t(1);
  for (uint8_t length = 1; length <= 32; length++) {
    const uint32_t expected = length <= 19 ? STEP_MS[length - 1] : 250;
    Keys sequence = t.watch(1);
    uint32_t darkAt = t.now;
    for (uint8_t i = 1; i < length; i++) {
      while (t.isDark()) t.wait(1);
      // The dark gap is a fifth of the step.
      TEST_ASSERT_UINT32_WITHIN(3, expected / 5, t.now - darkAt);
      sequence.push_back(t.litKey());
      while (!t.isDark()) t.wait(1);
      TEST_ASSERT_UINT32_WITHIN(3, expected, t.now - darkAt);
      darkAt = t.now;
    }
    if (length < 32) t.recall(sequence);
  }
}

void test_same_key_comes_twice_in_a_row_but_never_three_times() {
  uint16_t pairs = 0;
  for (uint32_t seed = 0; seed < 100; seed++) {
    SimonToy t(seed);
    for (uint8_t length = 1; length < 16; length++) t.recall(t.watch(length));
    const Keys seen = t.watch(16);
    for (uint8_t i = 1; i < 16; i++) {
      if (seen[i] != seen[i - 1]) continue;
      pairs++;
      if (i >= 2) TEST_ASSERT_TRUE(seen[i] != seen[i - 2]);
    }
  }
  // 1 in 16 of 1500.
  TEST_ASSERT_UINT16_WITHIN(40, 94, pairs);
}

void test_mistake_at_the_first_key_flashes_red_and_blinks_the_correct_key() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    SimonToy t(seed);
    const uint8_t key = t.watch(1)[0];
    t.tap(otherKey(key));
    checkMistakeDisplay(t, key, GRADIENT[key]);
  }
}

void test_mistake_later_in_the_sequence_blinks_the_key_that_was_due() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    SimonToy t(seed);
    for (uint8_t length = 1; length <= 4; length++) t.recall(t.watch(length));
    const Keys sequence = t.watch(5);
    for (uint8_t i = 0; i < 3; i++) t.pressCorrectly(sequence[i]);
    t.tap(otherKey(sequence[3]));
    checkMistakeDisplay(t, sequence[3], GRADIENT[sequence[3]]);
  }
}

void test_score_of_0_shows_only_the_pulse() {
  SimonToy t(1);
  playToScore(t, 0);
  checkScoreScreen(t, 0, 32);
}

void test_scores_from_1_light_that_many_keys_and_the_rest_pulse() {
  for (uint8_t score : {1, 5, 15}) {
    SimonToy t(score);
    playToScore(t, score);
    checkScoreScreen(t, score, 32);
  }
}

void test_partly_repeated_sequence_does_not_count_towards_the_score() {
  SimonToy t(1);
  for (uint8_t length = 1; length <= 3; length++) t.recall(t.watch(length));
  const Keys sequence = t.watch(4);
  for (uint8_t i = 0; i < 2; i++) t.pressCorrectly(sequence[i]);
  t.tap(otherKey(sequence[2]));
  t.wait(MISTAKE_DISPLAY_MS);
  checkScoreScreen(t, 3, 32);
}

void test_score_of_16_lights_all_keys_in_their_colors() {
  SimonToy t(1);
  playToScore(t, 16);
  checkScoreScreen(t, 16, 32);
}

void test_scores_from_17_show_how_far_they_are_above_16_in_white() {
  for (uint8_t score : {17, 24, 31}) {
    SimonToy t(score);
    playToScore(t, score);
    checkScoreScreen(t, score, 32);
  }
}

void test_every_key_is_about_equally_likely_to_start_a_run() {
  SimonToy t(1);
  uint16_t counts[KEY_COUNT] = {};
  for (uint16_t run = 0; run < 1600; run++) {
    const uint8_t key = t.watch(1)[0];
    counts[key]++;
    t.tap(otherKey(key));
    t.wait(MISTAKE_DISPLAY_MS);
    t.tap(key);
  }
  for (uint16_t count : counts) TEST_ASSERT_UINT16_WITHIN(40, 100, count);
}

void test_completing_32_keys_plays_a_rainbow_from_the_last_key() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    SimonToy t(seed);
    const uint8_t last = playToTheEnd(t);
    assertColor(GRADIENT[last], t.key(last));
    TEST_ASSERT_EQUAL_UINT8(last, t.litKey());
    checkCelebration(t, last);
  }
}

void test_waiting_light_for_32_follows_the_celebration() {
  SimonToy t(1);
  playToTheEnd(t);
  t.wait(CELEBRATION_MS - 20);
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const Color color = t.key(i);
    TEST_ASSERT_TRUE_MESSAGE(color == OFF || color.r != color.g, "white");
  }
  t.wait(20);
  checkScoreScreen(t, 32, 32);
}

void test_any_key_starts_a_new_run_while_waiting() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    SimonToy t(1);
    playToScore(t, 2);
    t.wait(3600000);
    t.tap(key);
    const uint8_t first = checkNewRun(t);
    t.pressCorrectly(first);  // the first press that counts
    TEST_ASSERT_EQUAL_UINT8(first, t.watch(2)[0]);
  }
}

void test_any_key_starts_a_new_run_after_completing_32_keys() {
  SimonToy t(1);
  playToTheEnd(t);
  t.wait(CELEBRATION_MS);
  t.tap(7);
  checkNewRun(t);
}

void test_score_is_that_of_the_latest_run() {
  SimonToy t(1);
  playToScore(t, 5);
  t.tap(7);
  playToScore(t, 1);
  checkScoreScreen(t, 1, 32);
}

void test_new_run_has_a_new_sequence() {
  SimonToy t(1);
  uint8_t different = 0;
  Keys previous;
  for (uint8_t run = 0; run < 10; run++) {
    for (uint8_t length = 1; length <= 3; length++) t.recall(t.watch(length));
    const Keys sequence = t.watch(4);
    if (sequence != previous) different++;
    previous = sequence;
    t.tap(otherKey(sequence[0]));
    t.wait(MISTAKE_DISPLAY_MS);
    t.tap(0);
  }
  TEST_ASSERT_EQUAL_UINT8(10, different);
}

void test_recall_has_no_time_limit() {
  SimonToy t(1);
  t.recall(t.watch(1));
  const Keys sequence = t.watch(2);
  t.waitInTheDark(100000);
  t.pressCorrectly(sequence[0]);
  t.wait(3600000);
  t.pressCorrectly(sequence[1]);
  TEST_ASSERT_EQUAL_UINT32(3, t.watch(3).size());
}

void test_pressed_key_fades_quickly_without_getting_brighter() {
  SimonToy t(1);
  t.recall(t.watch(1));
  const uint8_t key = t.watch(2)[0];
  t.tap(key);
  uint16_t previous = 255;
  for (uint16_t elapsed = 1; elapsed < 300; elapsed++) {
    t.wait(1);
    const Color color = t.key(key);
    const uint16_t sum = color.r + color.g + color.b;
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(previous, sum);
    TEST_ASSERT_UINT16_WITHIN_MESSAGE(6, previous, sum, "an abrupt change");
    previous = sum;
  }
  t.wait(1);
  TEST_ASSERT_TRUE(t.isDark());
}

void test_next_key_can_be_pressed_while_the_previous_one_fades() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    SimonToy t(seed);
    for (uint8_t length = 1; length <= 2; length++) t.recall(t.watch(length));
    const Keys sequence = t.watch(3);
    t.tap(sequence[0]);
    t.wait(100);
    const Color faded = t.key(sequence[0]);
    TEST_ASSERT_TRUE(faded != OFF);
    TEST_ASSERT_TRUE(faded != GRADIENT[sequence[0]]);
    t.tap(sequence[1]);
    // Fully lit again if it is the same Key.
    assertColor(GRADIENT[sequence[1]], t.key(sequence[1]));
    if (sequence[0] != sequence[1]) {
      assertColor(faded, t.key(sequence[0]));
      t.wait(200);
      assertColor(OFF, t.key(sequence[0]));
      TEST_ASSERT_EQUAL_UINT8(sequence[1], t.litKey());
    }
    t.settle();
    t.settle();
    t.pressCorrectly(sequence[2]);
    TEST_ASSERT_EQUAL_UINT32(4, t.watch(4).size());
  }
}

void test_presses_during_pauses_ripple_and_playback_are_ignored() {
  SimonToy t(1);
  SimonToy untouched(1);
  checkPressesIgnored(t, untouched, 1000 + 479);
  SimonToy other(1);
  const Keys first = other.watch(1);
  for (SimonToy *toy : {&t, &untouched}) {
    toy->wait(100);
    toy->tap(first[0]);
  }
  checkPressesIgnored(t, untouched, 500 + 500 + 570 + 456 - 1);
  t.settle();

  other.recall(first);
  t.recall(other.watch(2));
  TEST_ASSERT_EQUAL_UINT32(3, t.watch(3).size());
}

void test_presses_during_the_mistake_display_are_ignored() {
  SimonToy t(1);
  SimonToy untouched(1);
  for (SimonToy *toy : {&t, &untouched}) {
    const uint8_t key = toy->watch(1)[0];
    toy->tap(otherKey(key));
  }
  // Not up to its very end, as the last presses take effect after settling.
  checkPressesIgnored(t, untouched, MISTAKE_DISPLAY_MS - Toy::DEBOUNCE_MS);
  t.settle();
  checkScoreScreen(t, 0, 32);
}

void test_presses_during_the_celebration_are_ignored() {
  SimonToy t(1);
  SimonToy untouched(1);
  playToTheEnd(t);
  playToTheEnd(untouched);
  checkPressesIgnored(t, untouched, CELEBRATION_MS - Toy::DEBOUNCE_MS);
  t.settle();
  checkScoreScreen(t, 32, 32);
}

void test_late_updates_do_not_delay_playback() {
  SimonToy t(1);
  SimonToy late(1);
  t.wait(1200);
  late.wait(700);
  late.wait(500);
  assertSameFrame(t, late);
  TEST_ASSERT_FALSE(t.isDark());
}

// Opens the Menu with the corners and chooses Simon, which has to start
// afresh.
static void checkMenuAndNewRun(SimonToy &t) {
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(50);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(2);
  checkNewRun(t);
}

void test_corners_open_the_menu_in_every_phase_and_simon_starts_afresh() {
  SimonToy t(1);
  t.wait(300);  // in the opening pause
  checkMenuAndNewRun(t);

  t.openMenu();
  t.tap(2);
  t.wait(1200);  // in Playback
  t.litKey();
  checkMenuAndNewRun(t);

  t.openMenu();
  t.tap(2);
  t.recall(t.watch(1));
  const Keys sequence = t.watch(2);
  t.pressCorrectly(sequence[0]);  // in the middle of Recall
  checkMenuAndNewRun(t);

  t.openMenu();
  t.tap(2);
  t.recall(t.watch(1));
  t.wait(200);  // in the ripple
  TEST_ASSERT_FALSE(t.isDark());
  checkMenuAndNewRun(t);

  t.openMenu();
  t.tap(2);
  t.recall(t.watch(1));
  t.wait(600);  // in the pause after the ripple
  TEST_ASSERT_TRUE(t.isDark());
  checkMenuAndNewRun(t);

  t.openMenu();
  t.tap(2);
  playToTheEnd(t);
  t.wait(1000);  // in the celebration
  TEST_ASSERT_FALSE(t.isDark());
  checkMenuAndNewRun(t);

  t.openMenu();
  t.tap(2);
  const uint8_t key = t.watch(1)[0];
  t.tap(otherKey(key));
  t.wait(600);  // in the Mistake display
  TEST_ASSERT_EQUAL_UINT8(key, t.litKey());
  checkMenuAndNewRun(t);

  t.openMenu();
  t.tap(2);
  playToScore(t, 2);  // while waiting
  checkScoreScreen(t, 2, 32);
  checkMenuAndNewRun(t);
}

void test_simon_starts_afresh_after_the_menu_is_cancelled() {
  SimonToy t(1);
  for (uint8_t length = 1; length <= 3; length++) t.recall(t.watch(length));
  t.openMenu();
  t.settle();
  t.pressCorners();
  const uint32_t startedAt = t.now;
  t.waitInTheDark(1000);
  t.watch(1);
  TEST_ASSERT_UINT32_WITHIN(3, 1480, t.now - startedAt);  // the first speed
  t.waitInTheDark(700);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_key_lights_after_a_dark_pause_of_one_second);
  RUN_TEST(test_key_fades_in_and_out_in_its_color_for_80_percent_of_the_step);
  RUN_TEST(test_sequence_keeps_its_keys_and_grows_by_one_up_to_32);
  RUN_TEST(test_presses_count_as_soon_as_the_last_key_is_dark_but_not_before);
  RUN_TEST(test_presses_count_before_an_update_has_shown_the_end_of_playback);
  RUN_TEST(test_completed_sequence_plays_a_green_ripple_from_the_last_key);
  RUN_TEST(test_next_playback_starts_half_a_second_after_the_ripple);
  RUN_TEST(test_playback_speeds_up_by_5_percent_per_key_down_to_250_ms);
  RUN_TEST(test_same_key_comes_twice_in_a_row_but_never_three_times);
  RUN_TEST(
      test_mistake_at_the_first_key_flashes_red_and_blinks_the_correct_key);
  RUN_TEST(test_mistake_later_in_the_sequence_blinks_the_key_that_was_due);
  RUN_TEST(test_score_of_0_shows_only_the_pulse);
  RUN_TEST(test_scores_from_1_light_that_many_keys_and_the_rest_pulse);
  RUN_TEST(test_partly_repeated_sequence_does_not_count_towards_the_score);
  RUN_TEST(test_score_of_16_lights_all_keys_in_their_colors);
  RUN_TEST(test_scores_from_17_show_how_far_they_are_above_16_in_white);
  RUN_TEST(test_every_key_is_about_equally_likely_to_start_a_run);
  RUN_TEST(test_completing_32_keys_plays_a_rainbow_from_the_last_key);
  RUN_TEST(test_waiting_light_for_32_follows_the_celebration);
  RUN_TEST(test_any_key_starts_a_new_run_while_waiting);
  RUN_TEST(test_any_key_starts_a_new_run_after_completing_32_keys);
  RUN_TEST(test_score_is_that_of_the_latest_run);
  RUN_TEST(test_new_run_has_a_new_sequence);
  RUN_TEST(test_recall_has_no_time_limit);
  RUN_TEST(test_pressed_key_fades_quickly_without_getting_brighter);
  RUN_TEST(test_next_key_can_be_pressed_while_the_previous_one_fades);
  RUN_TEST(test_presses_during_pauses_ripple_and_playback_are_ignored);
  RUN_TEST(test_presses_during_the_mistake_display_are_ignored);
  RUN_TEST(test_presses_during_the_celebration_are_ignored);
  RUN_TEST(test_late_updates_do_not_delay_playback);
  RUN_TEST(test_corners_open_the_menu_in_every_phase_and_simon_starts_afresh);
  RUN_TEST(test_simon_starts_afresh_after_the_menu_is_cancelled);
  return UNITY_END();
}
