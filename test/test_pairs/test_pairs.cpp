#include <Fade.h>
#include <Pairs.h>
#include <Simon.h>
#include <Snake.h>
#include <Spot.h>

#include <algorithm>

#include "../HandheldToy.h"
#include "../PerceivedColor.h"
#include "../RunChecks.h"

void setUp() {}
void tearDown() {}

// The toy as it ships, powered on with Pairs as the saved Mode.
struct PairsToy : HandheldToy {
  Fade fade;
  Snake snake;
  Simon simon;
  Spot spot;
  Pairs pairs;

  explicit PairsToy(uint32_t seed, uint32_t startTime = 0)
      : HandheldToy(5, seed, startTime) {
    modes[0] = &fade;
    modes[1] = &snake;
    modes[2] = &simon;
    modes[3] = &spot;
    modes[4] = &pairs;
    toy.start(now, 5);
  }
};

// What the player learns from looking at a full Panel. Checks that it has eight
// colors on two Keys each.
struct Look {
  Color colors[KEY_COUNT];
  uint8_t partners[KEY_COUNT];

  explicit Look(const PairsToy &t) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      colors[key] = t.key(key);
      rainbowPosition(colors[key]);  // which checks that it is lit
      partners[key] = KEY_COUNT;
      for (uint8_t other = 0; other < KEY_COUNT; other++) {
        if (other == key || t.key(other) != t.key(key)) continue;
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, partners[key], "third Key");
        partners[key] = other;
      }
      TEST_ASSERT_TRUE_MESSAGE(partners[key] != KEY_COUNT, "no Partner");
    }
  }

  // The closest distance between any two of the colors.
  double closest() const {
    double result = 1000;
    for (uint8_t a = 0; a < KEY_COUNT; a++) {
      for (uint8_t b = 0; b < a; b++) {
        if (partners[a] == b) continue;
        result = fmin(result, perceivedDistance(colors[a], colors[b]));
      }
    }
    return result;
  }
};

void test_panel_appears_at_once_and_stays_visible() {
  PairsToy t(1, 0xFFFFFE00u);  // the clock wraps around after 512 ms
  const Look look(t);
  for (uint32_t duration : {1, 1000, 100000, 3600000}) {
    t.wait(duration);
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      assertColor(look.colors[key], t.key(key));
    }
  }
}

void test_colors_are_spread_randomly_over_the_keys() {
  uint16_t partners[KEY_COUNT][KEY_COUNT] = {};
  for (uint32_t seed = 0; seed < 1500; seed++) {
    const Look look{PairsToy(seed)};
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      partners[key][look.partners[key]]++;
    }
  }
  for (uint8_t a = 0; a < KEY_COUNT; a++) {
    for (uint8_t b = 0; b < KEY_COUNT; b++) {
      if (a != b) TEST_ASSERT_UINT16_WITHIN(50, 100, partners[a][b]);
    }
  }
}

void test_first_colors_are_at_least_20_apart() {
  bool seen[RAINBOW_LENGTH] = {};
  for (uint32_t seed = 0; seed < 1000; seed++) {
    const Look look{PairsToy(seed)};
    TEST_ASSERT_TRUE_MESSAGE(look.closest() > 20 - 0.001, "too similar");
    for (const Color &color : look.colors) seen[rainbowPosition(color)] = true;
  }
  // Not always the same few colors.
  TEST_ASSERT_GREATER_THAN(60, std::count(seen, seen + RAINBOW_LENGTH, true));
}

// A Key that is neither the given one nor its Partner. Different ones for
// different numbers from 0 to 6.
static uint8_t wrongKey(const Look &look, uint8_t key, uint8_t number = 0) {
  for (uint8_t other = 0;; other++) {
    TEST_ASSERT_LESS_THAN_UINT8(KEY_COUNT, other);
    if (other == key || other == look.partners[key]) continue;
    if (other < look.partners[other] && number-- == 0) return other;
  }
}

static uint8_t strength(const Color &color) {
  return std::max(color.r, std::max(color.g, color.b));
}

// Checks that a Key shows this color, but maybe darker. Returns how bright it
// is, from 0 to 1.
static double brightness(const Color &full, const Color &shown) {
  const double level = static_cast<double>(strength(shown)) / strength(full);
  TEST_ASSERT_TRUE_MESSAGE(fabs(full.r * level - shown.r) <= 1, "red");
  TEST_ASSERT_TRUE_MESSAGE(fabs(full.g * level - shown.g) <= 1, "green");
  TEST_ASSERT_TRUE_MESSAGE(fabs(full.b * level - shown.b) <= 1, "blue");
  return level;
}

static void checkSteady(const PairsToy &t, const Look &look, uint8_t key) {
  assertColor(look.colors[key], t.key(key));
}

// Checks for two breaths that a Key breathes, having been selected right now,
// and that the others in play, which are given as bits, do not change.
static void checkBreathing(PairsToy &t, const Look &look, uint8_t selected,
                           uint16_t inPlay = 0xFFFF) {
  double previous = brightness(look.colors[selected], t.key(selected));
  TEST_ASSERT_TRUE_MESSAGE(previous > 0.99, "not bright at first");
  for (uint16_t elapsed = 1; elapsed <= 4000; elapsed++) {
    t.wait(1);
    const double level = brightness(look.colors[selected], t.key(selected));
    TEST_ASSERT_TRUE_MESSAGE(level > 0.32, "too dark");
    TEST_ASSERT_TRUE_MESSAGE(fabs(level - previous) < 0.02, "abrupt");
    if (elapsed % 2000 == 1000) TEST_ASSERT_TRUE(level < 0.35);
    if (elapsed % 2000 == 0) TEST_ASSERT_TRUE(level > 0.99);
    if (elapsed % 2000 <= 1000 && elapsed % 2000 > 0) {
      TEST_ASSERT_TRUE_MESSAGE(level <= previous, "gets brighter");
    } else {
      TEST_ASSERT_TRUE_MESSAGE(level >= previous, "gets darker");
    }
    previous = level;
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if (key != selected && inPlay >> key & 1) checkSteady(t, look, key);
    }
  }
}

// Checks that two Partners, matched right now, go dark within 300 ms.
static void checkFadingOut(PairsToy &t, const Look &look, uint8_t key) {
  double previous[2] = {1, 1};
  for (uint16_t elapsed = 0; elapsed < 300; elapsed++) {
    const uint8_t keys[2] = {key, look.partners[key]};
    for (uint8_t i = 0; i < 2; i++) {
      const double level = brightness(look.colors[keys[i]], t.key(keys[i]));
      TEST_ASSERT_TRUE_MESSAGE(level <= previous[i], "gets brighter");
      if (elapsed == 50) TEST_ASSERT_TRUE_MESSAGE(level > 0.1, "no fade");
      previous[i] = level;
    }
    t.wait(1);
  }
  assertColor(OFF, t.key(key));
  assertColor(OFF, t.key(look.partners[key]));
}

static void checkWhite(const PairsToy &t, uint8_t key) {
  const Color color = t.key(key);
  TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(100, color.r, "not bright");
  assertColor({color.r, color.r, color.r}, color);
}

// Checks that a Key, which was the wrong one right now, flashes for 150 ms.
static void checkFlash(PairsToy &t, const Look &look, uint8_t key) {
  for (uint8_t elapsed = 0; elapsed < 150; elapsed++) {
    checkWhite(t, key);
    t.wait(1);
  }
  checkSteady(t, look, key);
}

void test_pressed_key_breathes_and_the_others_do_not() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    PairsToy t(key, 0xFFFFFA00u);  // the clock wraps during the first breath
    const Look look(t);
    t.tap(key);
    checkBreathing(t, look, key);
  }
}

void test_pressing_the_selected_key_again_deselects_it() {
  PairsToy t(1);
  const Look look(t);
  t.tap(5);
  t.wait(700);
  t.tap(5);
  for (uint16_t i = 0; i < 3000; i++) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) checkSteady(t, look, key);
    t.wait(1);
  }
  // The next press selects, instead of being compared with the first Key.
  t.tap(look.partners[5]);
  checkBreathing(t, look, look.partners[5]);
}

void test_partners_fade_out_within_300_ms_and_stay_dark() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    PairsToy t(seed, 0xFFFFFF00u);  // the clock wraps during the fade
    const Look look(t);
    const uint8_t key = seed % KEY_COUNT;
    t.tap(key);
    t.wait(seed * 100);
    t.tap(look.partners[key]);
    checkFadingOut(t, look, key);
    for (uint16_t i = 0; i < 1000; i++) {
      for (uint8_t other = 0; other < KEY_COUNT; other++) {
        if (other == key || other == look.partners[key]) {
          assertColor(OFF, t.key(other));
        } else {
          checkSteady(t, look, other);
        }
      }
      t.wait(1);
    }
  }
}

void test_matched_keys_do_nothing_from_the_moment_of_the_match() {
  PairsToy t(1);
  PairsToy untouched(1);
  const Look look(t);
  const uint8_t partner = look.partners[5];
  for (PairsToy *toy : {&t, &untouched}) {
    toy->tap(5);
    toy->wait(100);
    toy->tap(partner);
  }
  // Nothing is selected at first, and then another Key is.
  const uint8_t other = wrongKey(look, 5);
  for (uint16_t i = 0; i < 1000; i++) {
    if (i == 500) {
      t.tap(other);
      untouched.tap(other);
    }
    t.tap(i % 2 ? 5 : partner);
    assertSameFrame(untouched, t);
    t.wait(1);
    untouched.wait(1);
    assertSameFrame(untouched, t);
  }
  t.tap(look.partners[other]);
  checkFadingOut(t, look, other);
}

void test_mismatch_flashes_the_wrong_key_and_keeps_the_selection() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    PairsToy t(seed, 0xFFFFFFC0u);  // the clock wraps during the flash
    PairsToy untouched(seed, t.now);
    const Look look(t);
    const uint8_t key = seed % KEY_COUNT;
    const uint8_t wrong = wrongKey(look, key, seed % 7);
    t.tap(key);
    untouched.tap(key);
    t.tap(wrong);
    for (uint16_t elapsed = 0; elapsed < 3000; elapsed++) {
      for (uint8_t other = 0; other < KEY_COUNT; other++) {
        if (other == wrong && elapsed < 150) {
          checkWhite(t, other);
        } else {
          assertColor(untouched.key(other), t.key(other));
        }
      }
      t.wait(1);
      untouched.wait(1);
    }
    t.tap(look.partners[key]);
    checkFadingOut(t, look, key);
  }
}

void test_several_mismatches_in_a_row_flash_independently() {
  PairsToy t(1);
  const Look look(t);
  t.tap(5);
  const uint8_t first = wrongKey(look, 5, 0);
  const uint8_t second = wrongKey(look, 5, 1);
  t.tap(first);
  t.wait(50);
  t.tap(second);
  t.wait(99);
  checkWhite(t, first);
  checkWhite(t, second);
  t.wait(1);
  checkSteady(t, look, first);
  checkWhite(t, second);
  t.wait(50);
  checkSteady(t, look, second);

  // The same Key again while it still flashes starts its flash anew.
  t.tap(first);
  t.wait(100);
  t.tap(first);
  checkFlash(t, look, first);
  t.tap(look.partners[5]);
  checkFadingOut(t, look, 5);
}

void test_partner_can_be_pressed_while_a_mismatch_flashes() {
  PairsToy t(1);
  const Look look(t);
  const uint8_t wrong = wrongKey(look, 5);
  t.tap(5);
  t.tap(wrong);
  t.wait(20);
  t.tap(look.partners[5]);
  checkWhite(t, wrong);
  checkFadingOut(t, look, 5);
  checkSteady(t, look, wrong);
}

void test_flashing_key_can_be_selected() {
  PairsToy t(1);
  const Look look(t);
  const uint8_t wrong = wrongKey(look, 5);
  t.tap(5);
  t.settle();
  t.settle();
  t.tap(wrong);
  t.tap(5);  // deselected
  t.settle();
  t.settle();
  checkWhite(t, wrong);
  t.tap(wrong);
  checkBreathing(t, look, wrong);
}

void test_flashing_key_can_be_matched() {
  PairsToy t(1);
  const Look look(t);
  const uint8_t wrong = wrongKey(look, 5);
  t.tap(5);
  t.settle();
  t.settle();
  t.tap(wrong);
  t.tap(5);  // deselected
  t.tap(look.partners[wrong]);
  checkWhite(t, wrong);
  t.settle();
  t.settle();
  t.tap(wrong);
  checkFadingOut(t, look, wrong);
}

void test_keys_can_be_selected_and_matched_while_others_fade() {
  PairsToy t(1);
  const Look look(t);
  t.tap(5);
  t.tap(look.partners[5]);
  t.wait(50);
  const uint8_t next = wrongKey(look, 5);
  t.tap(next);
  TEST_ASSERT_TRUE(t.key(5) != OFF);
  checkBreathing(t, look, next, ~(1 << 5 | 1 << look.partners[5]));
  t.tap(look.partners[next]);
  checkFadingOut(t, look, next);
}

static const uint32_t RIPPLE_MS = 1000;
static const uint32_t PAUSE_MS = 500;

// Empties a full Panel, and returns the last Key pressed. Each number gives a
// different order. Lets each two Keys settle, as tapping all corners at once
// would open the Menu.
static uint8_t emptyPanel(PairsToy &t, uint8_t order = 0) {
  const Look look(t);
  bool done[KEY_COUNT] = {};
  uint8_t last = KEY_COUNT;
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const uint8_t key = (i + order) % KEY_COUNT;
    if (done[key]) continue;
    if (last != KEY_COUNT) t.settle();
    last = look.partners[key];
    done[key] = done[last] = true;
    t.tap(key);
    t.tap(last);
  }
  return last;
}

// Empties this many Panels, and waits for the one after them.
static void playTo(PairsToy &t, uint8_t emptied) {
  for (uint8_t i = 0; i < emptied; i++) {
    emptyPanel(t);
    t.wait(RIPPLE_MS + PAUSE_MS);
  }
}

// Whether a Key shows a rainbow color at full strength, as only a Key that is
// neither fading nor dark does.
static bool isFullyLit(const Color &color) {
  return color.r + color.g + color.b == 255;
}

void test_emptied_panel_plays_a_rainbow_ripple_from_the_last_key() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    PairsToy t(seed, 0xFFFFFF00u);  // the clock wraps during the ripple
    const Look look(t);
    const uint8_t last = emptyPanel(t, seed % KEY_COUNT);
    uint16_t litAt[KEY_COUNT] = {};
    bool reddish[KEY_COUNT] = {};
    bool greenish[KEY_COUNT] = {};
    bool bluish[KEY_COUNT] = {};
    for (uint16_t elapsed = 1; elapsed < RIPPLE_MS; elapsed++) {
      t.wait(1);
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        const Color color = t.key(i);
        if (!isFullyLit(color)) {
          // What the ripple does not cover fades out, as after every match.
          if (elapsed < 300 && litAt[i] == 0) {
            brightness(look.colors[i], color);
          } else {
            assertColor(OFF, color);
          }
          continue;
        }
        rainbowPosition(color);
        if (litAt[i] == 0) litAt[i] = elapsed;
        if (color.r > 150) reddish[i] = true;
        if (color.g > 150) greenish[i] = true;
        if (color.b > 150) bluish[i] = true;
      }
    }
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      TEST_ASSERT_TRUE(reddish[i] && greenish[i] && bluish[i]);
    }
    checkSpreading(litAt, last);
  }
}

void test_next_panel_appears_half_a_second_after_the_ripple() {
  PairsToy t(1, 0xFFFFFB00u);  // the clock wraps during the pause
  const Look previous(t);
  emptyPanel(t);
  t.wait(RIPPLE_MS - 20);
  TEST_ASSERT_FALSE(t.isDark());
  t.wait(20);
  t.waitInTheDark(PAUSE_MS - 1);
  t.wait(1);
  const Look look(t);
  uint8_t changed = 0;
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    if (look.colors[i] != previous.colors[i]) changed++;
  }
  TEST_ASSERT_GREATER_THAN_UINT8(8, changed);
  t.wait(3000);  // nothing is left of the previous Panel
  for (uint8_t i = 0; i < KEY_COUNT; i++) checkSteady(t, look, i);
  t.tap(5);
  checkBreathing(t, look, 5);
}

// How a Panel's colors lie along the rainbow.
struct Spread {
  // Between neighbors, except for the two that are farthest apart, as those may
  // lie on both sides of the unused part of the rainbow.
  double widestStep = 0;
  int length = RAINBOW_LENGTH;  // of the part used, in positions

  explicit Spread(const Look &look) {
    const Color *shown[RAINBOW_LENGTH] = {};
    for (const Color &color : look.colors) {
      shown[rainbowPosition(color)] = &color;
    }
    double widest = 0;
    int previous = 0;
    while (!shown[previous]) previous++;
    const int first = previous;
    for (int i = 1; i <= RAINBOW_LENGTH; i++) {
      const int position = (first + i) % RAINBOW_LENGTH;
      if (!shown[position]) continue;
      const int steps = first + i - previous;
      length = std::min(length, RAINBOW_LENGTH - steps);
      const double distance = perceivedDistance(
          *shown[previous % RAINBOW_LENGTH], *shown[position]);
      widestStep = fmax(widestStep, fmin(widest, distance));
      widest = fmax(widest, distance);
      previous = first + i;
    }
  }
};

void test_colors_get_closer_by_7_percent_down_to_7() {
  // 20 shortened by 7% for each emptied Panel.
  static const double DISTANCES[] = {
      20,      18.6,    17.298,  16.0871, 14.9610, 13.9138, 12.9398, 12.0340,
      11.1916, 10.4082, 9.6797,  9.0021,  8.3719,  7.7859,  7.2409};
  bool seenAtLimit[RAINBOW_LENGTH] = {};
  for (uint32_t seed = 0; seed < 100; seed++) {
    PairsToy t(seed);
    for (uint8_t emptied = 0; emptied < 20; emptied++) {
      const double distance = emptied < 15 ? DISTANCES[emptied] : 7;
      const Look look(t);
      TEST_ASSERT_TRUE_MESSAGE(look.closest() > distance - 0.001, "too close");
      TEST_ASSERT_TRUE_MESSAGE(look.closest() < distance + 1.6, "too far");
      const Spread spread(look);
      // The first Panels need the whole rainbow, which leaves no choice.
      if (emptied >= 3) {
        TEST_ASSERT_TRUE_MESSAGE(spread.widestStep < 1.5 * distance, "a gap");
      }
      if (emptied >= 15) {
        TEST_ASSERT_LESS_THAN_MESSAGE(RAINBOW_LENGTH / 2, spread.length,
                                      "most of the rainbow");
        for (const Color &color : look.colors) {
          seenAtLimit[rainbowPosition(color)] = true;
        }
      }
      emptyPanel(t, seed % KEY_COUNT);
      t.wait(RIPPLE_MS + PAUSE_MS);
    }
  }
  // That part begins anywhere. A few colors may not come up by chance.
  TEST_ASSERT_GREATER_THAN(
      240, std::count(seenAtLimit, seenAtLimit + RAINBOW_LENGTH, true));
}

void test_presses_are_ignored_until_the_next_panel_appears() {
  PairsToy t(1);
  PairsToy untouched(1);
  for (PairsToy *toy : {&t, &untouched}) {
    emptyPanel(*toy);
    toy->settle();  // twice, as all corners held at once would open the Menu
    toy->settle();
  }
  // Not up to the very end, as the last presses take effect after settling.
  checkPressesIgnored(t, untouched,
                      RIPPLE_MS + PAUSE_MS - 3 * Toy::DEBOUNCE_MS);
  t.settle();
  untouched.settle();
  const Look look(t);
  assertSameFrame(untouched, t);
  t.settle();
  t.settle();
  t.tap(5);
  checkBreathing(t, look, 5);
}

void test_press_counts_before_an_update_has_shown_the_next_panel() {
  PairsToy t(1);
  PairsToy ahead(1);
  for (PairsToy *toy : {&t, &ahead}) emptyPanel(*toy);
  ahead.wait(RIPPLE_MS + PAUSE_MS);
  const Look look(ahead);
  t.wait(RIPPLE_MS + PAUSE_MS - 1);
  t.now++;
  t.tap(5);
  checkBreathing(t, look, 5);
}

void test_late_updates_do_not_delay_the_next_panel() {
  PairsToy t(1);
  PairsToy late(1);
  emptyPanel(t);
  emptyPanel(late);
  t.wait(RIPPLE_MS + PAUSE_MS);
  late.wait(RIPPLE_MS + 200);
  late.wait(PAUSE_MS - 200);
  const Look look(late);
  assertSameFrame(t, late);
}

static void checkEasiestPanel(const PairsToy &t) {
  TEST_ASSERT_TRUE(Look(t).closest() > 20 - 0.001);
}

// Opens the Menu with the corners and chooses Pairs, which has to start afresh.
static void checkMenuAndNewPanel(PairsToy &t) {
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(50);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(4);
  checkEasiestPanel(t);
  t.wait(1000);
  checkEasiestPanel(t);  // nothing is selected, flashing or fading
  emptyPanel(t);
  t.wait(RIPPLE_MS + PAUSE_MS);
  TEST_ASSERT_TRUE(Look(t).closest() > 18.6 - 0.001);
}

void test_corners_open_the_menu_at_any_moment_and_pairs_starts_afresh() {
  PairsToy untouched(1);
  playTo(untouched, 3);
  checkMenuAndNewPanel(untouched);

  PairsToy selected(1);
  playTo(selected, 3);
  selected.tap(5);
  selected.wait(300);
  checkMenuAndNewPanel(selected);

  PairsToy matched(1);
  playTo(matched, 3);
  const Look look(matched);
  matched.tap(5);
  matched.tap(wrongKey(look, 5));
  matched.tap(look.partners[5]);
  matched.wait(20);
  checkMenuAndNewPanel(matched);

  // In the ripple and in the pause after it.
  for (uint16_t elapsed : {300, 1200}) {
    PairsToy emptied(1);
    playTo(emptied, 3);
    emptyPanel(emptied);
    emptied.wait(elapsed);
    checkMenuAndNewPanel(emptied);
  }
}

void test_pairs_starts_afresh_after_the_menu_is_cancelled() {
  PairsToy t(1);
  playTo(t, 16);
  TEST_ASSERT_TRUE(Look(t).closest() < 9);
  t.tap(5);
  t.openMenu();
  t.settle();
  t.pressCorners();
  checkEasiestPanel(t);
  t.wait(1000);
  checkEasiestPanel(t);
}

void test_pairs_can_be_chosen_from_another_mode() {
  PairsToy t(1);
  t.openMenu();
  t.tap(1);
  t.wait(1000);
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(4);
  checkEasiestPanel(t);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_panel_appears_at_once_and_stays_visible);
  RUN_TEST(test_colors_are_spread_randomly_over_the_keys);
  RUN_TEST(test_first_colors_are_at_least_20_apart);
  RUN_TEST(test_pressed_key_breathes_and_the_others_do_not);
  RUN_TEST(test_pressing_the_selected_key_again_deselects_it);
  RUN_TEST(test_partners_fade_out_within_300_ms_and_stay_dark);
  RUN_TEST(test_matched_keys_do_nothing_from_the_moment_of_the_match);
  RUN_TEST(test_mismatch_flashes_the_wrong_key_and_keeps_the_selection);
  RUN_TEST(test_several_mismatches_in_a_row_flash_independently);
  RUN_TEST(test_partner_can_be_pressed_while_a_mismatch_flashes);
  RUN_TEST(test_flashing_key_can_be_selected);
  RUN_TEST(test_flashing_key_can_be_matched);
  RUN_TEST(test_keys_can_be_selected_and_matched_while_others_fade);
  RUN_TEST(test_emptied_panel_plays_a_rainbow_ripple_from_the_last_key);
  RUN_TEST(test_next_panel_appears_half_a_second_after_the_ripple);
  RUN_TEST(test_colors_get_closer_by_7_percent_down_to_7);
  RUN_TEST(test_presses_are_ignored_until_the_next_panel_appears);
  RUN_TEST(test_press_counts_before_an_update_has_shown_the_next_panel);
  RUN_TEST(test_late_updates_do_not_delay_the_next_panel);
  RUN_TEST(test_corners_open_the_menu_at_any_moment_and_pairs_starts_afresh);
  RUN_TEST(test_pairs_starts_afresh_after_the_menu_is_cancelled);
  RUN_TEST(test_pairs_can_be_chosen_from_another_mode);
  return UNITY_END();
}
