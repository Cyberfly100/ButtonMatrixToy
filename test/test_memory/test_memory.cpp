#include <Fade.h>
#include <Memory.h>
#include <Snake.h>

#include <vector>

#include "../HandheldToy.h"

void setUp() {}
void tearDown() {}

// The gradient of Fade, which is taken from the owner's original program.
static const Color GRADIENT[KEY_COUNT] = {
    {0, 255, 0},   {45, 210, 0},  {93, 162, 0},  {141, 114, 0},
    {189, 66, 0},  {237, 18, 0},  {225, 0, 30},  {177, 0, 78},
    {129, 0, 126}, {81, 0, 174},  {33, 0, 222},  {0, 15, 240},
    {0, 63, 192},  {0, 111, 144}, {0, 159, 96},  {0, 207, 48},
};

static void assertColor(Color expected, Color actual) {
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.r, actual.r, "red");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.g, actual.g, "green");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.b, actual.b, "blue");
}

typedef std::vector<uint8_t> Keys;

// The toy as it ships, powered on with Memory as the saved Mode.
struct MemoryToy : HandheldToy {
  Fade fade;
  Snake snake;
  Memory memory;

  explicit MemoryToy(uint32_t seed, uint32_t startTime = 0)
      : HandheldToy(3, seed, startTime) {
    modes[0] = &fade;
    modes[1] = &snake;
    modes[2] = &memory;
    toy.start(now, 3);
  }

  Color key(uint8_t index) const { return toy.frame().keys[index]; }
  bool isDark() const {
    for (const Color &color : toy.frame().keys) {
      if (color != OFF) return false;
    }
    return true;
  }
  // Whether the Keys of the three Modes are lit, and no others.
  bool showsMenu() const {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if ((key(i) != OFF) != (i < 3)) return false;
    }
    return true;
  }
  // The only Key that is lit, which this checks.
  uint8_t litKey() const {
    uint8_t found = KEY_COUNT;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (key(i) == OFF) continue;
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, found, "a second lit Key");
      found = i;
    }
    TEST_ASSERT_TRUE_MESSAGE(found != KEY_COUNT, "no lit Key");
    return found;
  }
  // Watches Playback until this many Keys have lit up and gone dark again, and
  // returns them. What is still lit from Recall is not counted.
  Keys watch(uint8_t length) {
    for (uint16_t waited = 0; !isDark(); waited++) {
      TEST_ASSERT_LESS_THAN_UINT16_MESSAGE(2000, waited, "never dark");
      wait(1);
    }
    Keys seen;
    while (seen.size() < length) {
      for (uint16_t waited = 0; isDark(); waited++) {
        TEST_ASSERT_LESS_THAN_UINT16_MESSAGE(2000, waited, "no Playback");
        wait(1);
      }
      seen.push_back(litKey());
      while (!isDark()) {
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(seen.back(), litKey(), "no dark gap");
        wait(1);
      }
    }
    return seen;
  }
  // Presses a Key that has to be the next one of the Sequence, and waits until
  // it could be pressed again.
  void pressCorrectly(uint8_t correct) {
    tap(correct);
    assertColor(GRADIENT[correct], key(correct));
    settle();  // the press, and then the release
    settle();
  }
  // Repeats a Sequence of which Playback has just ended.
  void recall(const Keys &sequence) {
    for (uint8_t correct : sequence) pressCorrectly(correct);
  }
  // Waits while checking that every Key stays dark.
  void waitInTheDark(uint32_t duration) {
    TEST_ASSERT_TRUE_MESSAGE(isDark(), "a lit Key");
    for (uint32_t i = 0; i < duration; i++) {
      wait(1);
      TEST_ASSERT_TRUE_MESSAGE(isDark(), "a lit Key");
    }
  }
};

static uint8_t otherKey(uint8_t key) { return (key + 1) % KEY_COUNT; }

// Checks that all Keys are red and nothing else.
static void checkAllRed(const MemoryToy &t) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(0, t.key(i).r, "not red");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, t.key(i).g, "green");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, t.key(i).b, "blue");
  }
}

// Checks the two seconds after a Mistake, which has to have been made right
// now: a red flash, and then the correct Key blinking three times.
static void checkMistakeDisplay(MemoryToy &t, uint8_t correct) {
  checkAllRed(t);
  t.wait(250);
  checkAllRed(t);
  t.wait(250);
  for (uint8_t blink = 0; blink < 3; blink++) {
    for (uint16_t elapsed = 0; elapsed < 250; elapsed++) {
      TEST_ASSERT_EQUAL_UINT8(correct, t.litKey());
      assertColor(GRADIENT[correct], t.key(correct));
      t.wait(1);
    }
    t.waitInTheDark(249);
    t.wait(1);
  }
}

// Checks that a Run starts right now, and returns the only Key of its Sequence.
static uint8_t checkNewRun(MemoryToy &t) {
  t.waitInTheDark(1000);
  const uint32_t litAt = t.now;
  const Keys seen = t.watch(1);
  TEST_ASSERT_UINT32_WITHIN(3, 480, t.now - litAt);  // at the first speed
  t.waitInTheDark(700);  // in Recall, so there is no second Key
  return seen[0];
}

static const uint32_t MISTAKE_DISPLAY_MS = 2000;

// Plays a Run that ends in a Mistake after this many completed Sequences, and
// waits until the toy has finished showing it.
static void playToScore(MemoryToy &t, uint8_t score) {
  for (uint8_t length = 1; length <= score; length++) {
    t.recall(t.watch(length));
  }
  const uint8_t first = t.watch(score + 1)[0];
  t.tap(otherKey(first));
  t.wait(MISTAKE_DISPLAY_MS);
}

// Checks that this many Keys are bright white and the others lit in their
// rainbow colors, and that this stays so.
static void checkWhiteKeys(MemoryToy &t, uint8_t count) {
  for (uint16_t i = 0; i < 3000; i++) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      const Color color = t.key(key);
      if (key < count) {
        TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(100, color.r, "not bright");
        assertColor({color.r, color.r, color.r}, color);
      } else {
        assertColor(GRADIENT[key], color);
      }
    }
    t.wait(1);
  }
}

static const uint32_t CELEBRATION_MS = 3000;

// Completes a whole Run, and returns its last Key, which is the only one still
// lit.
static uint8_t playToTheEnd(MemoryToy &t) {
  for (uint8_t length = 1; length < 32; length++) t.recall(t.watch(length));
  const Keys sequence = t.watch(32);
  for (uint8_t i = 0; i < 31; i++) t.pressCorrectly(sequence[i]);
  t.wait(300);
  t.tap(sequence[31]);
  return sequence[31];
}

// Checks for ten seconds that the Keys from this one on pulse dim white
// together, and that the ones before are lit in their rainbow colors.
static void checkPulseFrom(MemoryToy &t, uint8_t firstPulsing) {
  uint8_t dimmest = 255;
  uint8_t brightest = 0;
  uint16_t turns = 0;
  bool rising = true;
  uint8_t previous = t.key(KEY_COUNT - 1).r;
  for (uint16_t elapsed = 0; elapsed < 10000; elapsed++) {
    const uint8_t level = t.key(KEY_COUNT - 1).r;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      const Color white = {level, level, level};
      assertColor(i < firstPulsing ? GRADIENT[i] : white, t.key(i));
    }
    TEST_ASSERT_UINT8_WITHIN_MESSAGE(1, previous, level, "an abrupt change");
    if (level != previous && (level > previous) != rising) {
      rising = !rising;
      turns++;
    }
    if (level < dimmest) dimmest = level;
    if (level > brightest) brightest = level;
    previous = level;
    t.wait(1);
  }
  TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(0, dimmest, "goes dark");
  TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(64, brightest, "not dim");
  TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(dimmest + 15, brightest, "no pulse");
  TEST_ASSERT_GREATER_THAN_UINT16_MESSAGE(4, turns, "no repeated pulse");
}

void test_first_key_lights_after_a_dark_pause_of_one_second() {
  MemoryToy t(1, 0xFFFFFE00u);  // the clock wraps around after 512 ms
  t.waitInTheDark(1000);
  t.wait(10);
  t.litKey();
}

void test_key_fades_in_and_out_in_its_color_for_80_percent_of_the_step() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    MemoryToy t(seed);
    t.wait(1000 + 240);
    const uint8_t key = t.litKey();
    assertColor(GRADIENT[key], t.key(key));

    MemoryToy again(seed);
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
    MemoryToy t(seed);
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
  MemoryToy t(1);
  MemoryToy ahead(1);  // shows when the last Key goes dark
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
  const uint8_t key = MemoryToy(1).watch(1)[0];
  MemoryToy t(1);
  t.wait(1479);
  TEST_ASSERT_EQUAL_UINT8(key, t.litKey());
  t.now++;
  t.press(key);
  assertColor(GRADIENT[key], t.key(key));
}

// How far apart two Keys are, squared.
static uint8_t distanceSquared(uint8_t a, uint8_t b) {
  const int rows = a / 4 - b / 4;
  const int columns = a % 4 - b % 4;
  return rows * rows + columns * columns;
}

// Checks that Keys light up in the order of their distance from the center.
static void checkSpreading(const uint16_t (&litAt)[KEY_COUNT], uint8_t center) {
  for (uint8_t a = 0; a < KEY_COUNT; a++) {
    for (uint8_t b = 0; b < KEY_COUNT; b++) {
      if (distanceSquared(center, a) < distanceSquared(center, b)) {
        TEST_ASSERT_LESS_THAN_UINT16(litAt[b], litAt[a]);
      }
    }
  }
}

void test_completed_sequence_plays_a_green_ripple_from_the_last_key() {
  bool completed[KEY_COUNT] = {};
  for (uint32_t seed = 0; seed < 200; seed++) {
    MemoryToy t(seed, 0xFFFFF900u);  // the clock wraps during the ripple
    const uint8_t last = t.watch(1)[0];
    completed[last] = true;
    t.tap(last);
    assertColor(GRADIENT[last], t.key(last));
    TEST_ASSERT_EQUAL_UINT8(last, t.litKey());
    uint16_t litAt[KEY_COUNT] = {};
    uint8_t brightest[KEY_COUNT] = {};
    for (uint16_t elapsed = 1; elapsed < 500; elapsed++) {
      t.wait(1);
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        const Color color = t.key(i);
        if (color == OFF) continue;
        // The last Key also still fades in its own color.
        if (i != last || elapsed >= 300) assertColor({0, color.g, 0}, color);
        if (litAt[i] == 0 && i != last) litAt[i] = elapsed;
        if (color.g > brightest[i]) brightest[i] = color.g;
      }
    }
    for (uint8_t green : brightest) {
      TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(200, green, "not reached");
    }
    checkSpreading(litAt, last);
  }
  for (bool key : completed) TEST_ASSERT_TRUE(key);
}

void test_next_playback_starts_half_a_second_after_the_ripple() {
  MemoryToy t(1);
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
  MemoryToy t(1);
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
    MemoryToy t(seed);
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
    MemoryToy t(seed);
    const uint8_t key = t.watch(1)[0];
    t.tap(otherKey(key));
    checkMistakeDisplay(t, key);
  }
}

void test_mistake_later_in_the_sequence_blinks_the_key_that_was_due() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    MemoryToy t(seed);
    for (uint8_t length = 1; length <= 4; length++) t.recall(t.watch(length));
    const Keys sequence = t.watch(5);
    for (uint8_t i = 0; i < 3; i++) t.pressCorrectly(sequence[i]);
    t.tap(otherKey(sequence[3]));
    checkMistakeDisplay(t, sequence[3]);
  }
}

void test_score_of_0_shows_only_the_pulse() {
  MemoryToy t(1);
  playToScore(t, 0);
  checkPulseFrom(t, 0);
}

void test_scores_from_1_light_that_many_keys_and_the_rest_pulse() {
  for (uint8_t score : {1, 5, 15}) {
    MemoryToy t(score);
    playToScore(t, score);
    checkPulseFrom(t, score);
  }
}

void test_partly_repeated_sequence_does_not_count_towards_the_score() {
  MemoryToy t(1);
  for (uint8_t length = 1; length <= 3; length++) t.recall(t.watch(length));
  const Keys sequence = t.watch(4);
  for (uint8_t i = 0; i < 2; i++) t.pressCorrectly(sequence[i]);
  t.tap(otherKey(sequence[2]));
  t.wait(MISTAKE_DISPLAY_MS);
  checkPulseFrom(t, 3);
}

void test_score_of_16_lights_all_keys_in_their_colors() {
  MemoryToy t(1);
  playToScore(t, 16);
  checkWhiteKeys(t, 0);
}

void test_scores_from_17_show_how_far_they_are_above_16_in_white() {
  for (uint8_t score : {17, 24, 31}) {
    MemoryToy t(score);
    playToScore(t, score);
    checkWhiteKeys(t, score - 16);
  }
}

void test_every_key_is_about_equally_likely_to_start_a_run() {
  MemoryToy t(1);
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
    MemoryToy t(seed);
    const uint8_t last = playToTheEnd(t);
    assertColor(GRADIENT[last], t.key(last));
    TEST_ASSERT_EQUAL_UINT8(last, t.litKey());
    uint16_t litAt[KEY_COUNT] = {};
    bool reddish[KEY_COUNT] = {};
    bool greenish[KEY_COUNT] = {};
    bool bluish[KEY_COUNT] = {};
    uint16_t allLit = 0;
    for (uint16_t elapsed = 1; elapsed < CELEBRATION_MS; elapsed++) {
      t.wait(1);
      uint8_t lit = 0;
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        const Color color = t.key(i);
        if (color == OFF) continue;
        lit++;
        if (litAt[i] == 0 && i != last) litAt[i] = elapsed;
        if (color.r > 150) reddish[i] = true;
        if (color.g > 150) greenish[i] = true;
        if (color.b > 150) bluish[i] = true;
      }
      if (lit == KEY_COUNT) allLit++;
    }
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      TEST_ASSERT_TRUE(reddish[i] && greenish[i] && bluish[i]);
    }
    // The ripple never lights the whole grid.
    TEST_ASSERT_GREATER_THAN_UINT16(1000, allLit);
    checkSpreading(litAt, last);
  }
}

void test_waiting_light_for_32_follows_the_celebration() {
  MemoryToy t(1);
  playToTheEnd(t);
  t.wait(CELEBRATION_MS - 20);
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const Color color = t.key(i);
    TEST_ASSERT_TRUE_MESSAGE(color == OFF || color.r != color.g, "white");
  }
  t.wait(20);
  checkWhiteKeys(t, 16);
}

void test_any_key_starts_a_new_run_while_waiting() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    MemoryToy t(1);
    playToScore(t, 2);
    t.wait(3600000);
    t.tap(key);
    const uint8_t first = checkNewRun(t);
    t.pressCorrectly(first);  // the first press that counts
    TEST_ASSERT_EQUAL_UINT8(first, t.watch(2)[0]);
  }
}

void test_any_key_starts_a_new_run_after_completing_32_keys() {
  MemoryToy t(1);
  playToTheEnd(t);
  t.wait(CELEBRATION_MS);
  t.tap(7);
  checkNewRun(t);
}

void test_score_is_that_of_the_latest_run() {
  MemoryToy t(1);
  playToScore(t, 5);
  t.tap(7);
  playToScore(t, 1);
  checkPulseFrom(t, 1);
}

void test_new_run_has_a_new_sequence() {
  MemoryToy t(1);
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
  MemoryToy t(1);
  t.recall(t.watch(1));
  const Keys sequence = t.watch(2);
  t.waitInTheDark(100000);
  t.pressCorrectly(sequence[0]);
  t.wait(3600000);
  t.pressCorrectly(sequence[1]);
  TEST_ASSERT_EQUAL_UINT32(3, t.watch(3).size());
}

void test_pressed_key_fades_quickly_without_getting_brighter() {
  MemoryToy t(1);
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
    MemoryToy t(seed);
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

static void assertSameFrame(const MemoryToy &expected, const MemoryToy &t) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    assertColor(expected.key(i), t.key(i));
  }
}

// Presses all Keys but one corner, as all four would open the Menu, over and
// over for some time, and checks that this changes nothing compared to a toy
// that is left alone.
static void checkPressesIgnored(MemoryToy &t, MemoryToy &untouched,
                                uint32_t duration) {
  for (uint32_t i = 0; i < duration; i++) {
    t.tap(i % 15);
    assertSameFrame(untouched, t);
    t.wait(1);
    untouched.wait(1);
    assertSameFrame(untouched, t);
  }
}

void test_presses_during_pauses_ripple_and_playback_are_ignored() {
  MemoryToy t(1);
  MemoryToy untouched(1);
  checkPressesIgnored(t, untouched, 1000 + 479);
  MemoryToy other(1);
  const Keys first = other.watch(1);
  for (MemoryToy *toy : {&t, &untouched}) {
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
  MemoryToy t(1);
  MemoryToy untouched(1);
  for (MemoryToy *toy : {&t, &untouched}) {
    const uint8_t key = toy->watch(1)[0];
    toy->tap(otherKey(key));
  }
  // Not up to its very end, as the last presses take effect after settling.
  checkPressesIgnored(t, untouched, MISTAKE_DISPLAY_MS - Toy::DEBOUNCE_MS);
  t.settle();
  checkPulseFrom(t, 0);
}

void test_presses_during_the_celebration_are_ignored() {
  MemoryToy t(1);
  MemoryToy untouched(1);
  playToTheEnd(t);
  playToTheEnd(untouched);
  checkPressesIgnored(t, untouched, CELEBRATION_MS - Toy::DEBOUNCE_MS);
  t.settle();
  checkWhiteKeys(t, 16);
}

void test_late_updates_do_not_delay_playback() {
  MemoryToy t(1);
  MemoryToy late(1);
  t.wait(1200);
  late.wait(700);
  late.wait(500);
  assertSameFrame(t, late);
  TEST_ASSERT_FALSE(t.isDark());
}

// Opens the Menu with the corners and chooses Memory, which has to start
// afresh.
static void checkMenuAndNewRun(MemoryToy &t) {
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(50);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(2);
  checkNewRun(t);
}

void test_corners_open_the_menu_in_every_phase_and_memory_starts_afresh() {
  MemoryToy t(1);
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
  checkPulseFrom(t, 2);
  checkMenuAndNewRun(t);
}

void test_memory_starts_afresh_after_the_menu_is_cancelled() {
  MemoryToy t(1);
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
  RUN_TEST(test_corners_open_the_menu_in_every_phase_and_memory_starts_afresh);
  RUN_TEST(test_memory_starts_afresh_after_the_menu_is_cancelled);
  return UNITY_END();
}
