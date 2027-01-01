#include <Fade.h>
#include <Memory.h>
#include <Pairs.h>
#include <Simon.h>
#include <Snake.h>
#include <Spot.h>

#include <algorithm>
#include <initializer_list>

#include "../HandheldToy.h"
#include "../PanelChecks.h"
#include "../PerceivedColor.h"
#include "../RunChecks.h"

void setUp() {}
void tearDown() {}

static const uint32_t MISMATCH_MS = 1000;

// The toy as it ships, powered on with Memory as the saved Mode.
struct MemoryToy : HandheldToy {
  Fade fade;
  Snake snake;
  Simon simon;
  Spot spot;
  Pairs pairs;
  Memory memory;

  explicit MemoryToy(uint32_t seed, uint32_t startTime = 0)
      : HandheldToy(6, seed, startTime) {
    modes[0] = &fade;
    modes[1] = &snake;
    modes[2] = &simon;
    modes[3] = &spot;
    modes[4] = &pairs;
    modes[5] = &memory;
    toy.start(now, 6);
  }
};

// Learns a new Panel by pressing every Key once. As a Key is only matched once
// it is pressed, none is dark before its turn.
static Look explore(MemoryToy &t) {
  Color seen[KEY_COUNT];
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    t.settle();
    t.tap(key);
    seen[key] = t.key(key);
  }
  return Look(seen);
}

// The first Panel that a toy with this seed shows, learned from another one.
static Look firstPanel(uint32_t seed) {
  MemoryToy twin(seed);
  return explore(twin);
}

static uint16_t bits(std::initializer_list<uint8_t> keys) {
  uint16_t result = 0;
  for (uint8_t key : keys) result |= 1 << key;
  return result;
}

static void checkHidden(const HandheldToy &t, uint8_t key) {
  const uint8_t level = t.key(key).r;
  assertColor({level, level, level}, t.key(key));
  TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(9, level, "too dark");
  TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(41, level, "not dim");
}

// Checks that these Keys show their colors, and that all others are hidden
// except for the dark ones. Both are given as bits.
static void checkShown(const HandheldToy &t, const Look &look, uint16_t shown,
                       uint16_t dark = 0) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (shown >> key & 1) {
      assertColor(look.colors[key], t.key(key));
    } else if (dark >> key & 1) {
      assertColor(OFF, t.key(key));
    } else {
      checkHidden(t, key);
    }
  }
}

static void checkAllHidden(const HandheldToy &t) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) checkHidden(t, key);
}

// Waits while checking what is shown, as above.
static void waitShowing(MemoryToy &t, const Look &look, uint32_t duration,
                        uint16_t shown, uint16_t dark = 0) {
  checkShown(t, look, shown, dark);
  for (uint32_t i = 0; i < duration; i++) {
    t.wait(1);
    checkShown(t, look, shown, dark);
  }
}

void test_all_keys_glow_the_same_dim_white_at_the_start() {
  MemoryToy t(1, 0xFFFFFE00u);  // the clock wraps around after 512 ms
  const Color hidden = t.key(0);
  for (uint32_t duration : {0, 1, 1000, 100000, 3600000}) {
    t.wait(duration);
    checkAllHidden(t);
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      assertColor(hidden, t.key(key));
    }
  }
}

void test_eight_colors_are_at_least_20_apart_on_every_panel() {
  bool seen[RAINBOW_LENGTH] = {};
  for (uint32_t seed = 0; seed < 1000; seed++) {
    const Look look = firstPanel(seed);
    TEST_ASSERT_TRUE_MESSAGE(look.closest() > 20 - 0.001, "too similar");
    for (const Color &color : look.colors) seen[rainbowPosition(color)] = true;
  }
  // Not always the same few colors.
  TEST_ASSERT_GREATER_THAN(60, std::count(seen, seen + RAINBOW_LENGTH, true));
}

void test_first_key_shows_its_color_until_a_second_one_is_pressed() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    MemoryToy t(key, 0xFFFFFE00u);
    const Look look = firstPanel(key);
    t.tap(key);
    waitShowing(t, look, 2000, bits({key}));
    t.wait(3600000);
    checkShown(t, look, bits({key}));
  }
}

void test_pressing_the_showing_key_again_does_nothing() {
  MemoryToy t(1);
  const Look look = firstPanel(1);
  t.tap(5);
  for (uint8_t i = 0; i < 5; i++) {
    t.wait(100);
    t.tap(5);
    checkShown(t, look, bits({5}));
  }
  t.wait(100);
  t.tap(look.partners[5]);
  checkFadingOut(t, look, 5);
}

void test_partners_fade_out_within_300_ms_and_stay_dark() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    MemoryToy t(seed, 0xFFFFFF00u);  // the clock wraps during the fade
    const Look look = firstPanel(seed);
    const uint8_t key = seed % KEY_COUNT;
    t.tap(key);
    t.wait(seed * 5);
    t.tap(look.partners[key]);
    checkFadingOut(t, look, key);
    waitShowing(t, look, 1000, 0, bits({key, look.partners[key]}));
  }
}

void test_next_key_can_be_pressed_while_partners_fade() {
  MemoryToy t(1);
  const Look look = firstPanel(1);
  const uint8_t next = wrongKey(look, 5);
  t.tap(5);
  t.tap(look.partners[5]);
  t.wait(50);
  t.tap(next);
  TEST_ASSERT_TRUE(t.key(5) != OFF);
  assertColor(look.colors[next], t.key(next));
  t.wait(250);
  waitShowing(t, look, 1000, bits({next}), bits({5, look.partners[5]}));
}

void test_matched_keys_do_nothing_from_the_moment_of_the_match() {
  MemoryToy t(1);
  MemoryToy untouched(1);
  const Look look = firstPanel(1);
  const uint8_t partner = look.partners[5];
  for (MemoryToy *toy : {&t, &untouched}) {
    toy->tap(5);
    toy->wait(100);
    toy->tap(partner);
  }
  // No Key shows at first, then one does, and then two of a Mismatch.
  for (uint16_t i = 0; i < 2500; i++) {
    for (MemoryToy *toy : {&t, &untouched}) {
      if (i == 500) toy->tap(wrongKey(look, 5, 0));
      if (i == 1000) toy->tap(wrongKey(look, 5, 1));
    }
    t.tap(i % 2 ? 5 : partner);
    assertSameFrame(untouched, t);
    t.wait(1);
    untouched.wait(1);
    assertSameFrame(untouched, t);
  }
  checkShown(t, look, 0, bits({5, partner}));
}

void test_mismatch_shows_both_colors_for_one_second() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    MemoryToy t(seed, 0xFFFFFE00u);  // the clock wraps in that second
    const Look look = firstPanel(seed);
    const uint8_t first = seed % KEY_COUNT;
    const uint8_t second = wrongKey(look, first, seed % 7);
    t.tap(first);
    t.wait(seed * 10);
    t.tap(second);
    waitShowing(t, look, MISMATCH_MS - 1, bits({first, second}));
    t.wait(1);
    waitShowing(t, look, 2000, 0);
    // The next press is a first one again.
    t.tap(look.partners[second]);
    waitShowing(t, look, 2000, bits({look.partners[second]}));
  }
}

void test_press_during_a_mismatch_hides_both_and_starts_the_next_turn() {
  const Look look = firstPanel(1);
  const uint8_t second = wrongKey(look, 5);
  for (uint8_t next = 0; next < KEY_COUNT; next++) {
    for (uint16_t elapsed : {60, 500, 999}) {
      MemoryToy t(1, 0xFFFFFF00u);
      t.tap(5);
      t.tap(second);
      t.wait(elapsed);
      t.tap(next);
      waitShowing(t, look, 1500, bits({next}));
      t.tap(look.partners[next]);
      checkFadingOut(t, look, next);
    }
  }
}

void test_press_before_an_update_has_hidden_a_mismatch_counts_the_same() {
  const Look look = firstPanel(1);
  const uint8_t second = wrongKey(look, 5);
  for (uint8_t next = 0; next < KEY_COUNT; next++) {
    MemoryToy t(1);
    t.tap(5);
    t.tap(second);
    t.wait(MISMATCH_MS - 1);
    t.now += 200;
    t.tap(next);
    waitShowing(t, look, 1500, bits({next}));
    t.tap(look.partners[next]);
    checkFadingOut(t, look, next);
  }
}

// Reads the score off the waiting light.
static uint8_t shownScore(const MemoryToy &t) {
  uint8_t score = 0;
  while (score < KEY_COUNT && t.key(score) == GRADIENT[score]) score++;
  for (uint8_t key = score; key < KEY_COUNT; key++) {
    const uint8_t level = t.key(key).r;
    assertColor({level, level, level}, t.key(key));
  }
  return score;
}

// Plays a Panel to its end without another Mismatch, and returns the score.
static uint8_t finish(MemoryToy &t, const Look &look) {
  t.settle();  // twice, in case a Key has just been tapped
  t.settle();
  emptyPanel(t, look);  // presses on Keys that are already dark do nothing
  t.wait(RIPPLE_MS);
  return shownScore(t);
}

void test_emptied_panel_plays_a_rainbow_ripple_from_the_last_key() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    MemoryToy t(seed, 0xFFFFFF00u);  // the clock wraps during the ripple
    const Look look = firstPanel(seed);
    checkEmptiedRipple(t, look, emptyPanel(t, look, seed % KEY_COUNT));
  }
}

void test_score_of_16_follows_the_ripple_and_stays() {
  MemoryToy t(1, 0xFFFFFB00u);  // the clock wraps while the score shows
  TEST_ASSERT_EQUAL_UINT8(16, finish(t, firstPanel(1)));
  checkWhiteKeys(t, 0);
}

void test_presses_during_the_ripple_are_ignored() {
  const Look look = firstPanel(1);
  MemoryToy t(1);
  MemoryToy untouched(1);
  for (MemoryToy *toy : {&t, &untouched}) {
    emptyPanel(*toy, look);
    toy->settle();  // twice, as all corners held at once would open the Menu
    toy->settle();
  }
  // Not up to the very end, as the last presses take effect after settling.
  checkPressesIgnored(t, untouched, RIPPLE_MS - 3 * Toy::DEBOUNCE_MS);
  t.settle();
  TEST_ASSERT_EQUAL_UINT8(16, shownScore(t));
}

void test_any_key_starts_a_new_run_and_reveals_nothing() {
  const Look previous = firstPanel(1);
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    MemoryToy t(1);
    finish(t, previous);
    t.wait(5000);
    t.press(key);
    for (uint16_t i = 0; i < 3000; i++) {  // also while it stays held
      checkAllHidden(t);
      t.wait(1);
    }
    t.release(key);
    t.wait(1000);
    checkAllHidden(t);
    const Look look = explore(t);
    uint8_t changed = 0;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (look.partners[i] != previous.partners[i]) changed++;
    }
    TEST_ASSERT_GREATER_THAN_UINT8(8, changed);
  }
}

void test_press_before_an_update_has_shown_the_score_starts_a_new_run() {
  MemoryToy t(1);
  emptyPanel(t, firstPanel(1));
  t.wait(RIPPLE_MS - 1);
  t.now++;
  t.tap(5);
  checkAllHidden(t);
  t.wait(1000);
  checkAllHidden(t);
}

// A player who never forgets, and who knows no more than what was shown.
static void playPerfectly(MemoryToy &t, uint32_t order) {
  Color seen[KEY_COUNT] = {};  // OFF for a Key not seen yet
  uint8_t left[KEY_COUNT];     // the Keys in play, in the order of trying them
  for (uint8_t i = 0; i < KEY_COUNT; i++) left[i] = (i * 5 + order) % KEY_COUNT;
  uint8_t count = KEY_COUNT;

  const auto reveal = [&](uint8_t key) {
    t.tap(key);
    seen[key] = t.key(key);
  };
  const auto take = [&](uint8_t a, uint8_t b) {
    uint8_t *const end = std::remove_if(
        left, left + count, [&](uint8_t key) { return key == a || key == b; });
    count = end - left;
  };
  // A Key in play that was seen with the same color, or KEY_COUNT.
  const auto knownPartner = [&](uint8_t key) -> uint8_t {
    for (uint8_t i = 0; i < count; i++) {
      if (left[i] != key && seen[left[i]] == seen[key]) return left[i];
    }
    return KEY_COUNT;
  };
  const auto nextUnseen = [&]() -> uint8_t {
    for (uint8_t i = 0; i < count; i++) {
      if (seen[left[i]] == OFF) return left[i];
    }
    return KEY_COUNT;
  };

  while (count > 2) {
    t.settle();
    t.settle();
    uint8_t first = KEY_COUNT;
    for (uint8_t i = 0; i < count && first == KEY_COUNT; i++) {
      const uint8_t key = left[i];
      if (seen[key] != OFF && knownPartner(key) != KEY_COUNT) first = key;
    }
    if (first == KEY_COUNT) first = nextUnseen();
    reveal(first);
    uint8_t second = knownPartner(first);
    if (second == KEY_COUNT) second = nextUnseen();
    reveal(second);
    if (seen[first] == seen[second]) take(first, second);
  }
  t.settle();
  t.settle();
  t.tap(left[0]);
  t.tap(left[1]);
  t.wait(RIPPLE_MS);
}

void test_perfect_memory_always_scores_16() {
  for (uint32_t seed = 0; seed < 1000; seed++) {
    MemoryToy t(seed);
    // What was seen in the first Run does not count in the second one.
    for (uint8_t run = 0; run < 2; run++) {
      playPerfectly(t, seed);
      TEST_ASSERT_EQUAL_UINT8(16, shownScore(t));
      t.tap(5);
    }
  }
}

// The Keys of four colors, two each, on the Panel of seed 1.
struct FourColors {
  const Look look = firstPanel(1);
  const uint8_t a = 5, a2 = look.partners[a];
  const uint8_t b = wrongKey(look, a, 0), b2 = look.partners[b];
  const uint8_t c = wrongKey(look, a, 1), c2 = look.partners[c];
  const uint8_t d = wrongKey(look, a, 2), d2 = look.partners[d];
};

// Checks the score after these presses on that Panel and no further Mismatch,
// whether or not each Mismatch is cut short by the next press.
static void checkScore(uint8_t score, std::initializer_list<uint8_t> presses) {
  const Look look = firstPanel(1);
  for (uint16_t gap : {60, 999, 1000, 3000}) {
    MemoryToy t(1, 0xFFFFF800u);
    for (uint8_t key : presses) {
      t.tap(key);
      t.wait(gap);
    }
    TEST_ASSERT_EQUAL_UINT8(score, finish(t, look));
  }
}

void test_first_look_costs_nothing_whether_lucky_or_not() {
  const FourColors k;
  checkScore(16, {k.a, k.a2});
  checkScore(16, {k.a, k.b});
  checkScore(16, {k.a, k.a, k.b});  // its second press is no earlier look
}

void test_mismatch_costs_a_point_if_the_partner_of_the_first_key_was_seen() {
  const FourColors k;
  checkScore(15, {k.a, k.b, k.b2, k.c});
  checkScore(15, {k.a, k.b, k.a2, k.c});
}

void test_mismatch_costs_a_point_if_the_second_key_was_seen() {
  const FourColors k;
  checkScore(15, {k.a, k.b, k.c, k.a});
  checkScore(15, {k.a, k.b, k.c, k.b});
}

void test_mismatch_costs_only_one_point_if_both_reasons_apply() {
  const FourColors k;
  checkScore(15, {k.a, k.b, k.a2, k.b});
}

void test_mismatch_costs_nothing_if_remembering_could_not_prevent_it() {
  const FourColors k;
  // The first Key was seen, but not its Partner.
  checkScore(16, {k.a, k.b, k.a, k.c});
  // The Partner of the second Key was seen, but not that Key itself.
  checkScore(16, {k.a, k.b, k.c, k.a2});
  checkScore(16, {k.a, k.b, k.c, k.d});
}

void test_keys_of_the_last_mismatch_count_as_seen() {
  const FourColors k;
  checkScore(15, {k.a, k.b, k.a, k.b});
  checkScore(15, {k.a, k.b, k.b, k.a});
  checkScore(16, {k.a, k.b, k.b, k.c});
  checkScore(16, {k.a, k.b, k.a, k.a2});
}

void test_matches_cost_nothing_and_later_mismatches_still_count() {
  const FourColors k;
  checkScore(15, {k.a, k.b, k.a, k.a2, k.c, k.b});
  checkScore(16, {k.a, k.b, k.a, k.a2, k.c, k.d});
  checkScore(14, {k.a, k.b, k.c, k.a, k.d, k.b});
}

void test_score_drops_to_0_and_no_further() {
  const FourColors k;
  for (uint16_t mismatches : {1, 5, 15, 16, 17, 300}) {
    MemoryToy t(1);
    t.tap(k.a);
    t.tap(k.b);
    for (uint16_t i = 0; i < mismatches; i++) {
      t.settle();
      t.settle();
      t.tap(k.a);
      t.tap(k.b);
    }
    const uint8_t score = mismatches < 16 ? 16 - mismatches : 0;
    TEST_ASSERT_EQUAL_UINT8(score, finish(t, k.look));
    checkPulseFrom(t, score);

    // The next Run starts at 16 again.
    t.tap(5);
    playPerfectly(t, 0);
    TEST_ASSERT_EQUAL_UINT8(16, shownScore(t));
  }
}

void test_late_updates_do_not_delay_the_score() {
  const FourColors k;
  MemoryToy t(1);
  MemoryToy late(1);
  for (MemoryToy *toy : {&t, &late}) {
    for (uint8_t key : {k.a, k.b, k.c, k.a}) {
      toy->tap(key);
      toy->wait(1000);
    }
    emptyPanel(*toy, k.look);
  }
  t.wait(RIPPLE_MS);
  t.wait(700);
  late.wait(RIPPLE_MS + 700);
  assertSameFrame(t, late);
}

// Opens the Menu with the corners and chooses Memory, which has to start
// afresh.
static void checkMenuAndNewRun(MemoryToy &t) {
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(50);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(5);
  for (uint16_t i = 0; i < 2000; i++) {
    checkAllHidden(t);
    t.wait(1);
  }
  playPerfectly(t, 0);
  TEST_ASSERT_EQUAL_UINT8(16, shownScore(t));
}

void test_corners_open_the_menu_in_every_phase_and_memory_starts_afresh() {
  const FourColors k;
  // In the middle of each of these turns, and after them.
  const uint8_t presses[] = {k.a, k.b, k.a, k.b, k.a, k.a2, k.c};
  for (uint8_t count = 0; count <= 7; count++) {
    MemoryToy t(1);
    for (uint8_t i = 0; i < count; i++) {
      t.wait(100);
      t.tap(presses[i]);
    }
    checkMenuAndNewRun(t);
  }
  // In the ripple, and while the score shows.
  for (uint16_t elapsed : {0, 300, 1500}) {
    MemoryToy t(1);
    emptyPanel(t, k.look);
    t.wait(elapsed);
    checkMenuAndNewRun(t);
  }
}

void test_memory_starts_afresh_after_the_menu_is_cancelled() {
  const FourColors k;
  MemoryToy t(1);
  for (uint8_t key : {k.a, k.b, k.a, k.b, k.c, k.c2, k.d}) {
    t.tap(key);
    t.wait(100);
  }
  t.openMenu();
  t.settle();
  t.pressCorners();
  checkAllHidden(t);
  t.wait(1000);
  checkAllHidden(t);
  t.releaseCorners();
  playPerfectly(t, 0);
  TEST_ASSERT_EQUAL_UINT8(16, shownScore(t));
}

void test_memory_can_be_chosen_from_another_mode() {
  MemoryToy t(1);
  t.openMenu();
  t.tap(1);
  t.wait(1000);
  checkMenuAndNewRun(t);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_all_keys_glow_the_same_dim_white_at_the_start);
  RUN_TEST(test_eight_colors_are_at_least_20_apart_on_every_panel);
  RUN_TEST(test_first_key_shows_its_color_until_a_second_one_is_pressed);
  RUN_TEST(test_pressing_the_showing_key_again_does_nothing);
  RUN_TEST(test_partners_fade_out_within_300_ms_and_stay_dark);
  RUN_TEST(test_next_key_can_be_pressed_while_partners_fade);
  RUN_TEST(test_matched_keys_do_nothing_from_the_moment_of_the_match);
  RUN_TEST(test_mismatch_shows_both_colors_for_one_second);
  RUN_TEST(test_press_during_a_mismatch_hides_both_and_starts_the_next_turn);
  RUN_TEST(test_press_before_an_update_has_hidden_a_mismatch_counts_the_same);
  RUN_TEST(test_emptied_panel_plays_a_rainbow_ripple_from_the_last_key);
  RUN_TEST(test_score_of_16_follows_the_ripple_and_stays);
  RUN_TEST(test_presses_during_the_ripple_are_ignored);
  RUN_TEST(test_any_key_starts_a_new_run_and_reveals_nothing);
  RUN_TEST(test_press_before_an_update_has_shown_the_score_starts_a_new_run);
  RUN_TEST(test_perfect_memory_always_scores_16);
  RUN_TEST(test_first_look_costs_nothing_whether_lucky_or_not);
  RUN_TEST(
      test_mismatch_costs_a_point_if_the_partner_of_the_first_key_was_seen);
  RUN_TEST(test_mismatch_costs_a_point_if_the_second_key_was_seen);
  RUN_TEST(test_mismatch_costs_only_one_point_if_both_reasons_apply);
  RUN_TEST(test_mismatch_costs_nothing_if_remembering_could_not_prevent_it);
  RUN_TEST(test_keys_of_the_last_mismatch_count_as_seen);
  RUN_TEST(test_matches_cost_nothing_and_later_mismatches_still_count);
  RUN_TEST(test_score_drops_to_0_and_no_further);
  RUN_TEST(test_late_updates_do_not_delay_the_score);
  RUN_TEST(test_corners_open_the_menu_in_every_phase_and_memory_starts_afresh);
  RUN_TEST(test_memory_starts_afresh_after_the_menu_is_cancelled);
  RUN_TEST(test_memory_can_be_chosen_from_another_mode);
  return UNITY_END();
}
