#include <algorithm>

#include "../HandheldToy.h"
#include "../PerceivedColor.h"
#include "../RainbowRippleCheck.h"
#include "../RunChecks.h"
#include "../ShippedToy.h"

void setUp() {}
void tearDown() {}

// Any number of Keys, with one bit per Key.
typedef uint16_t Keys;
static const uint32_t ALL_SETS = 65536;

static bool has(Keys keys, uint8_t key) { return keys >> key & 1; }

static uint8_t sizeOf(Keys keys) {
  uint8_t count = 0;
  for (uint8_t key = 0; key < KEY_COUNT; key++) count += has(keys, key);
  return count;
}

static uint8_t lowestOf(Keys keys) {
  uint8_t key = 0;
  while (!has(keys, key)) key++;
  return key;
}

// The Keys that a press flips: itself and those right next to it.
static Keys flippedBy(uint8_t key) {
  Keys flipped = 0;
  for (uint8_t other = 0; other < KEY_COUNT; other++) {
    if (distanceSquared(key, other) <= 1) flipped |= 1 << other;
  }
  return flipped;
}

// The tests' own solver: tries all sets of Keys once.
struct Solver {
  enum : uint8_t { UNSOLVABLE = 255 };
  uint8_t presses[ALL_SETS];  // the fewest that solve each grid
  Keys solutions[ALL_SETS];   // one with so few
  uint8_t ways[ALL_SETS];     // how many there are with so few

  Solver() {
    std::fill(presses, presses + ALL_SETS, +UNSOLVABLE);
    for (uint32_t set = 0; set < ALL_SETS; set++) {
      Keys grid = 0;
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        if (has(set, key)) grid ^= flippedBy(key);
      }
      if (sizeOf(set) == presses[grid]) ways[grid]++;
      if (sizeOf(set) >= presses[grid]) continue;
      ways[grid] = 1;
      presses[grid] = sizeOf(set);
      solutions[grid] = set;
    }
  }
};
static const Solver SOLVER;

// Powered on with Lights Out as the saved Mode.
struct LightsOutToy : ShippedToy {
  explicit LightsOutToy(uint32_t seed, uint32_t startTime = 0)
      : ShippedToy(7, seed, startTime) {}

  // The Keys that are lit at full strength. Those that fade do not count.
  Keys lit() const {
    Keys result = 0;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (isFullyLit(key(i))) result |= 1 << i;
    }
    return result;
  }
  // The one color of all lit Keys, which this checks. There must be some.
  Color litColor() const {
    Color color = OFF;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (key(i) == OFF) continue;
      if (color == OFF) color = key(i);
      assertColor(color, key(i));
    }
    rainbowPosition(color);  // which checks that it is at full strength
    return color;
  }
};

// Checks that exactly these Keys are lit, in this color.
static void checkGrid(const LightsOutToy &t, Keys lit, const Color &color) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    assertColor(has(lit, i) ? color : OFF, t.key(i));
  }
}

void test_first_puzzle_appears_at_once_and_takes_one_press() {
  for (uint32_t seed = 0; seed < 100; seed++) {
    LightsOutToy t(seed, 0xFFFFFE00u);  // the clock wraps after 512 ms
    const Color color = t.litColor();
    const Keys grid = t.lit();
    TEST_ASSERT_EQUAL_UINT8(1, SOLVER.presses[grid]);
    for (uint16_t i = 0; i < 2000; i++) {
      t.wait(1);
      checkGrid(t, grid, color);
    }
  }
}

void test_press_flips_the_key_and_its_direct_neighbors() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    for (uint32_t seed = 0; seed < 50; seed++) {
      LightsOutToy t(seed);
      const Color color = t.litColor();
      const Keys grid = t.lit();
      if (grid == flippedBy(key)) continue;  // it would be solved
      t.tap(key);
      // Keys that light up do so at once, and no other changes.
      TEST_ASSERT_EQUAL_HEX16(grid ^ flippedBy(key),
                              t.lit() & ~(grid & flippedBy(key)));
      t.wait(200);
      checkGrid(t, grid ^ flippedBy(key), color);
      t.tap(key);  // undoes it
      t.wait(200);
      checkGrid(t, grid, color);
    }
  }
}

void test_keys_that_go_dark_fade_out_within_200_ms() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    LightsOutToy t(seed, 0xFFFFFFC0u);  // the clock wraps during the fade
    const Color color = t.litColor();
    const Keys grid = t.lit();
    const uint8_t pressed = lowestOf(grid);
    if (flippedBy(pressed) == grid) continue;
    const Keys fading = grid & flippedBy(pressed);
    t.tap(pressed);
    for (uint16_t elapsed = 0; elapsed < 200; elapsed++) {
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        if (!has(fading, key)) continue;
        const double level = brightness(color, t.key(key));
        // The shared curve after none, a quarter and half of its time.
        if (elapsed == 0) TEST_ASSERT_TRUE(level > 0.99);
        if (elapsed == 50) TEST_ASSERT_TRUE(fabs(level - 0.356) < 0.01);
        if (elapsed == 100) TEST_ASSERT_TRUE(fabs(level - 0.119) < 0.01);
      }
      t.wait(1);
    }
    checkGrid(t, grid ^ flippedBy(pressed), color);
  }
}

void test_presses_during_a_fade_act_on_the_real_grid() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    LightsOutToy t(seed);
    const Color color = t.litColor();
    Keys grid = t.lit();
    // Neighbors, so that the second press flips some Keys back.
    for (uint8_t key : {5, 6, 9, 10, 4}) {
      t.tap(key);
      grid ^= flippedBy(key);
      if (grid == 0) break;
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        if (has(grid, i)) assertColor(color, t.key(i));  // fully lit at once
      }
      t.wait(20);
    }
    if (grid == 0) continue;
    t.wait(200);
    checkGrid(t, grid, color);
  }
}

static const uint32_t GREEN_MS = 500;
static const uint32_t PAUSE_MS = 500;

// Presses these Keys from the first to the last, and returns the last one. Lets
// each settle, as tapping all corners at once would open the Menu.
static uint8_t pressAll(LightsOutToy &t, Keys keys) {
  uint8_t last = KEY_COUNT;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (!has(keys, key)) continue;
    if (last != KEY_COUNT) t.settle();
    t.tap(key);
    last = key;
  }
  return last;
}

// Solves the Puzzle with the fewest presses, and returns the last Key.
static uint8_t solve(LightsOutToy &t) {
  return pressAll(t, SOLVER.solutions[t.lit()]);
}

// Solves this many Puzzles, and waits for the one after them.
static void playTo(LightsOutToy &t, uint8_t solved) {
  for (uint8_t i = 0; i < solved; i++) {
    solve(t);
    t.wait(RIPPLE_MS + PAUSE_MS);
  }
}

// Starts at the last moment of a ripple.
static void checkNextPuzzleAfterPause(LightsOutToy &t) {
  t.wait(1);
  t.waitInTheDark(PAUSE_MS - 1);
  t.wait(1);
  t.litColor();
  TEST_ASSERT_TRUE(SOLVER.presses[t.lit()] != SOLVER.UNSOLVABLE);
}

// Checks the rainbow for a Puzzle of this color, solved right now.
static void checkRainbow(LightsOutToy &t, uint8_t last, const Color &color) {
  Color colors[KEY_COUNT];
  for (Color &key : colors) key = color;
  checkRainbowRipple(t, last, colors, 200);
  checkNextPuzzleAfterPause(t);
}

// The same for the green ripple. The color must have no green in it, to be told
// from the ripple.
static void checkGreen(LightsOutToy &t, uint8_t last, const Color &color) {
  TEST_ASSERT_EQUAL_UINT8(0, color.g);
  uint16_t litAt[KEY_COUNT] = {};
  uint8_t brightest[KEY_COUNT] = {};
  for (uint16_t elapsed = 1; elapsed < GREEN_MS; elapsed++) {
    t.wait(1);
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      const Color shown = t.key(i);
      if (shown.g == 0) {
        if (elapsed >= 200) assertColor(OFF, shown);
        brightness(color, shown);
        continue;
      }
      assertColor({0, shown.g, 0}, shown);
      if (litAt[i] == 0) litAt[i] = elapsed;
      brightest[i] = std::max(brightest[i], shown.g);
    }
  }
  for (uint8_t green : brightest) TEST_ASSERT_GREATER_THAN_UINT8(200, green);
  checkSpreading(litAt, last);
  checkNextPuzzleAfterPause(t);
}

// The next seed from this one on for which the Puzzle after this many solved
// ones has a color without green.
static uint32_t seedWithoutGreen(uint32_t seed, uint8_t solved) {
  while (true) {
    LightsOutToy t(seed);
    playTo(t, solved);
    if (t.litColor().g == 0) return seed;
    seed++;
  }
}

void test_solving_with_the_fewest_presses_plays_a_rainbow_ripple() {
  for (uint32_t seed = 0; seed < 10; seed++) {
    LightsOutToy t(seed, 0xFFFFFF00u);  // the clock wraps during the ripple
    for (uint8_t i = 0; i < 16; i++) {
      const Color color = t.litColor();
      checkRainbow(t, solve(t), color);
    }
  }
}

void test_solving_with_a_detour_plays_a_green_ripple() {
  uint32_t seed = 0;
  for (uint8_t i = 0; i < 20; i++, seed++) {
    const uint8_t solved = i % 10;
    seed = seedWithoutGreen(seed, solved);
    LightsOutToy t(seed);
    playTo(t, solved);
    const Color color = t.litColor();
    // Any other solution: the same grid with other Keys, if they are more.
    const Keys grid = t.lit();
    uint8_t detour = 0;
    while (SOLVER.presses[grid ^ flippedBy(detour)] < SOLVER.presses[grid]) {
      detour++;
    }
    t.tap(detour);
    t.settle();
    t.settle();
    checkGreen(t, solve(t), color);
  }
}

void test_an_undone_press_counts() {
  uint32_t seed = 0;
  for (uint8_t i = 0; i < 20; i++, seed++) {
    seed = seedWithoutGreen(seed, i % 10);
    LightsOutToy t(seed);
    playTo(t, i % 10);
    const Color color = t.litColor();
    const Keys grid = t.lit();
    uint8_t key = 0;
    while (flippedBy(key) == grid) key++;
    for (uint8_t taps = 0; taps < 2; taps++) {
      t.tap(key);
      t.wait(200);
    }
    TEST_ASSERT_EQUAL_HEX16(grid, t.lit());
    checkGreen(t, solve(t), color);
  }
}

void test_presses_are_ignored_until_the_next_puzzle_appears() {
  LightsOutToy t(1);
  LightsOutToy untouched(1);
  solve(t);
  solve(untouched);
  for (LightsOutToy *toy : {&t, &untouched}) {
    toy->settle();  // as the Key pressed last
    toy->settle();
  }
  // Not up to the very end, as the last presses take effect after settling.
  checkPressesIgnored(t, untouched,
                      RIPPLE_MS + PAUSE_MS - 3 * Toy::DEBOUNCE_MS);
  t.settle();
  untouched.settle();
  t.litColor();
  assertSameFrame(untouched, t);
  t.settle();
  const Color color = t.litColor();
  // They did not count either.
  checkRainbow(t, solve(t), color);
}

void test_press_counts_before_an_update_has_shown_the_next_puzzle() {
  LightsOutToy ahead(1);
  playTo(ahead, 1);
  const Keys grid = ahead.lit();
  LightsOutToy t(1);
  solve(t);
  t.wait(RIPPLE_MS + PAUSE_MS - 1);
  t.now++;
  const uint8_t key = flippedBy(0) == grid ? 15 : 0;
  t.tap(key);
  t.wait(200);
  TEST_ASSERT_EQUAL_HEX16(grid ^ flippedBy(key), t.lit());
}

void test_late_updates_do_not_delay_the_next_puzzle() {
  LightsOutToy t(1);
  solve(t);
  t.wait(RIPPLE_MS + 200);
  t.wait(PAUSE_MS - 201);
  TEST_ASSERT_TRUE(t.isDark());
  t.wait(1);
  t.litColor();
}

void test_puzzles_get_one_press_longer_after_every_two() {
  uint16_t longer[8] = {};  // from Puzzle 15 on, by presses
  for (uint32_t seed = 0; seed < 300; seed++) {
    LightsOutToy t(seed);
    for (uint8_t solved = 0; solved < 34; solved++) {
      const uint8_t presses = SOLVER.presses[t.lit()];
      if (solved < 14) {
        TEST_ASSERT_EQUAL_UINT8(1 + solved / 2, presses);
      } else {
        TEST_ASSERT_TRUE(presses >= 5 && presses <= 7);
        longer[presses]++;
      }
      playTo(t, 1);
    }
  }
  for (uint8_t presses : {5, 6, 7}) {
    TEST_ASSERT_UINT16_WITHIN(150, 2000, longer[presses]);
  }
}

void test_no_puzzle_comes_twice_in_a_row() {
  for (uint32_t seed = 0; seed < 500; seed++) {
    LightsOutToy t(seed);
    for (uint8_t solved = 0; solved < 24; solved++) {
      const Keys previous = t.lit();
      playTo(t, 1);
      TEST_ASSERT_TRUE(t.lit() != previous);
    }
  }
}

void test_all_puzzles_of_a_length_are_equally_likely() {
  static uint16_t counts[ALL_SETS] = {};
  uint32_t shown[8] = {};
  double ways[8] = {};
  for (uint32_t seed = 0; seed < 2000; seed++) {
    LightsOutToy t(seed);
    for (uint8_t solved = 0; solved < 14; solved++) {
      const Keys grid = t.lit();
      counts[grid]++;
      shown[SOLVER.presses[grid]]++;
      ways[SOLVER.presses[grid]] += SOLVER.ways[grid];
      playTo(t, 1);
    }
  }
  uint16_t grids[8] = {};
  double allWays[8] = {};
  for (uint32_t grid = 0; grid < ALL_SETS; grid++) {
    const uint8_t presses = SOLVER.presses[grid];
    if (presses == SOLVER.UNSOLVABLE) continue;
    grids[presses]++;
    allWays[presses] += SOLVER.ways[grid];
    // Few enough that each has to come up about equally often.
    if (presses == 1) TEST_ASSERT_UINT16_WITHIN(75, 250, counts[grid]);
    if (presses == 7) TEST_ASSERT_UINT16_WITHIN(55, 125, counts[grid]);
  }
  TEST_ASSERT_EQUAL_UINT16(16, grids[1]);
  TEST_ASSERT_EQUAL_UINT16(32, grids[7]);
  // Of the others, those with many Shortest Solutions must not be favored.
  for (uint8_t presses = 1; presses <= 7; presses++) {
    const double expected = allWays[presses] / grids[presses];
    const double average = ways[presses] / shown[presses];
    TEST_ASSERT_TRUE_MESSAGE(fabs(average / expected - 1) < 0.05, "favored");
  }
}

void test_each_puzzle_has_a_clearly_different_color() {
  bool seen[RAINBOW_LENGTH] = {};
  for (uint32_t seed = 0; seed < 200; seed++) {
    LightsOutToy t(seed);
    for (uint8_t solved = 0; solved < 20; solved++) {
      const Color previous = t.litColor();
      seen[rainbowPosition(previous)] = true;
      playTo(t, 1);
      TEST_ASSERT_TRUE(perceivedDistance(previous, t.litColor()) > 25 - 0.001);
    }
  }
  TEST_ASSERT_EQUAL(RAINBOW_LENGTH,
                    std::count(seen, seen + RAINBOW_LENGTH, true));
}

static const uint32_t HINT_AFTER_MS = 30000;
static const uint16_t HINT_BREATH_MS = 1500;

// Waits from the last press, or from when the Puzzle appeared, until half a
// breath into the Hint, where it is white. Checks that the grid is steady until
// it begins, and returns its Key.
static uint8_t awaitHint(LightsOutToy &t, Keys grid, const Color &color) {
  t.wait(200);  // for Keys that fade
  for (uint32_t waited = 200; waited < HINT_AFTER_MS; waited += 100) {
    checkGrid(t, grid, color);
    t.wait(100);
  }
  checkGrid(t, grid, color);  // it begins with the look of the Key
  t.wait(HINT_BREATH_MS / 2);
  uint8_t hinted = KEY_COUNT;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const Color shown = t.key(key);
    if (shown == (has(grid, key) ? color : OFF)) continue;
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, hinted, "a second Hint");
    hinted = key;
    assertColor({shown.r, shown.r, shown.r}, shown);
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(20, shown.r, "hard to see");
    TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(64, shown.r, "not dim");
  }
  TEST_ASSERT_TRUE_MESSAGE(hinted != KEY_COUNT, "no Hint");
  // Pressing it leads to the dark grid in the fewest presses.
  TEST_ASSERT_EQUAL_UINT8(SOLVER.presses[grid] - 1,
                          SOLVER.presses[grid ^ flippedBy(hinted)]);
  return hinted;
}

static uint8_t awaitHint(LightsOutToy &t) {
  return awaitHint(t, t.lit(), t.litColor());
}

void test_hint_breathes_on_one_key_until_a_press() {
  bool seenOnLit = false;
  bool seenOnDark = false;
  for (uint32_t seed = 0; seed < 12; seed++) {
    LightsOutToy t(seed, 0xFFFF0000u);  // the clock wraps during the Hint
    playTo(t, seed);
    const Keys grid = t.lit();
    const Color color = t.litColor();
    const uint8_t hinted = awaitHint(t);
    const Color look = has(grid, hinted) ? color : OFF;
    (has(grid, hinted) ? seenOnLit : seenOnDark) = true;
    const Color white = t.key(hinted);
    Color previous = white;
    for (uint32_t elapsed = HINT_BREATH_MS / 2 + 1; elapsed < 40000;
         elapsed++) {
      t.wait(1);
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        if (key == hinted) continue;
        assertColor(has(grid, key) ? color : OFF, t.key(key));
      }
      const Color shown = t.key(hinted);
      if (elapsed % HINT_BREATH_MS == 0) assertColor(look, shown);
      if (elapsed % HINT_BREATH_MS == HINT_BREATH_MS / 2) {
        assertColor(white, shown);
      }
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(2, previous.r, shown.r, "abrupt");
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(2, previous.g, shown.g, "abrupt");
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(2, previous.b, shown.b, "abrupt");
      previous = shown;
    }
  }
  TEST_ASSERT_TRUE(seenOnLit && seenOnDark);
}

void test_press_ends_the_hint_and_acts_as_usual() {
  for (uint8_t pressed = 0; pressed < KEY_COUNT; pressed++) {
    LightsOutToy t(pressed);
    playTo(t, 5);
    const Keys grid = t.lit();
    const Color color = t.litColor();
    awaitHint(t);
    t.tap(pressed);
    TEST_ASSERT_EQUAL_HEX16(grid ^ flippedBy(pressed),
                            t.lit() & ~(grid & flippedBy(pressed)));
    // Which checks that the grid is steady for 30 seconds from here on.
    awaitHint(t, grid ^ flippedBy(pressed), color);
  }
}

void test_no_hint_while_the_player_keeps_pressing() {
  LightsOutToy t(1);
  playTo(t, 8);
  const Color color = t.litColor();
  Keys grid = t.lit();
  for (uint8_t i = 0; i < 10; i++) {
    t.tap(5);
    grid ^= flippedBy(5);
    t.wait(200);
    for (uint16_t waited = 200; waited < HINT_AFTER_MS - 1; waited++) {
      checkGrid(t, grid, color);
      t.wait(1);
    }
  }
}

void test_following_hints_solves_any_puzzle_in_the_fewest_presses() {
  for (uint32_t seed = 0; seed < 60; seed++) {
    LightsOutToy t(seed);
    playTo(t, seed % 20);
    const Color color = t.litColor();
    Keys grid = t.lit();
    for (uint8_t detour = 0; detour < seed % 4; detour++) {
      const uint8_t key = (seed + 5 * detour) % KEY_COUNT;
      if (grid == flippedBy(key)) break;
      t.tap(key);
      grid ^= flippedBy(key);
    }
    for (uint8_t left = SOLVER.presses[grid]; left > 0; left--) {
      const uint8_t hinted = awaitHint(t, grid, color);
      t.tap(hinted);
      grid ^= flippedBy(hinted);
    }
    TEST_ASSERT_EQUAL_HEX16(0, grid);
    t.wait(GREEN_MS - 1);
    checkNextPuzzleAfterPause(t);
  }
}

void test_hint_costs_the_rainbow_whether_followed_or_not() {
  uint32_t seed = 0;
  for (uint8_t i = 0; i < 20; i++, seed++) {
    const uint8_t solved = i % 10;
    seed = seedWithoutGreen(seed, solved);
    LightsOutToy t(seed);
    playTo(t, solved);
    const Color color = t.litColor();
    const Keys solution = SOLVER.solutions[t.lit()];
    const uint8_t hinted = awaitHint(t);
    uint8_t last = KEY_COUNT;
    if (i % 2) {  // follows it first
      t.tap(hinted);
      last = hinted;
      if (sizeOf(solution) > 1) {
        t.wait(200);
        last = solve(t);
      }
    } else {
      last = pressAll(t, solution);
    }
    checkGreen(t, last, color);
    // Only for that Puzzle.
    const Color next = t.litColor();
    checkRainbow(t, solve(t), next);
  }
}

void test_no_hint_just_before_30_seconds_leaves_the_rainbow() {
  LightsOutToy t(1);
  const Color color = t.litColor();
  t.wait(HINT_AFTER_MS - 1);
  checkRainbow(t, solve(t), color);
}

// Checks that Lights Out has just started afresh, by solving three Puzzles.
static void checkFreshStart(LightsOutToy &t) {
  for (uint8_t presses : {1, 1, 2}) {
    const Color color = t.litColor();
    TEST_ASSERT_EQUAL_UINT8(presses, SOLVER.presses[t.lit()]);
    t.settle();  // a corner may just have been pressed in the Menu
    t.settle();
    checkRainbow(t, solve(t), color);
  }
}

static void checkMenuAndFreshStart(LightsOutToy &t) {
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(50);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(6);
  checkFreshStart(t);
}

void test_corners_open_the_menu_at_any_moment_and_lights_out_starts_afresh() {
  LightsOutToy untouched(1);
  playTo(untouched, 8);
  checkMenuAndFreshStart(untouched);

  LightsOutToy fading(1);
  playTo(fading, 8);
  fading.tap(5);
  checkMenuAndFreshStart(fading);

  LightsOutToy hinted(1);
  playTo(hinted, 8);
  awaitHint(hinted);
  checkMenuAndFreshStart(hinted);

  // In the ripple and in the pause after it.
  for (uint16_t elapsed : {300, 1200}) {
    LightsOutToy solved(1);
    playTo(solved, 20);
    solve(solved);
    solved.wait(elapsed);
    checkMenuAndFreshStart(solved);
  }
}

void test_lights_out_starts_afresh_after_the_menu_closes_without_a_choice() {
  LightsOutToy cancelled(1);
  playTo(cancelled, 16);
  cancelled.openMenu();
  cancelled.settle();
  cancelled.pressCorners();
  cancelled.settle();
  cancelled.releaseCorners();
  checkFreshStart(cancelled);

  LightsOutToy timedOut(1);
  playTo(timedOut, 16);
  timedOut.openMenu();
  timedOut.wait(Toy::MENU_TIMEOUT_MS);
  checkFreshStart(timedOut);
}

void test_lights_out_can_be_chosen_from_another_mode() {
  LightsOutToy t(1);
  t.openMenu();
  t.tap(1);
  t.wait(1000);
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(6);
  checkFreshStart(t);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_puzzle_appears_at_once_and_takes_one_press);
  RUN_TEST(test_press_flips_the_key_and_its_direct_neighbors);
  RUN_TEST(test_keys_that_go_dark_fade_out_within_200_ms);
  RUN_TEST(test_presses_during_a_fade_act_on_the_real_grid);
  RUN_TEST(test_solving_with_the_fewest_presses_plays_a_rainbow_ripple);
  RUN_TEST(test_solving_with_a_detour_plays_a_green_ripple);
  RUN_TEST(test_an_undone_press_counts);
  RUN_TEST(test_presses_are_ignored_until_the_next_puzzle_appears);
  RUN_TEST(test_press_counts_before_an_update_has_shown_the_next_puzzle);
  RUN_TEST(test_late_updates_do_not_delay_the_next_puzzle);
  RUN_TEST(test_puzzles_get_one_press_longer_after_every_two);
  RUN_TEST(test_no_puzzle_comes_twice_in_a_row);
  RUN_TEST(test_all_puzzles_of_a_length_are_equally_likely);
  RUN_TEST(test_each_puzzle_has_a_clearly_different_color);
  RUN_TEST(test_hint_breathes_on_one_key_until_a_press);
  RUN_TEST(test_press_ends_the_hint_and_acts_as_usual);
  RUN_TEST(test_no_hint_while_the_player_keeps_pressing);
  RUN_TEST(test_following_hints_solves_any_puzzle_in_the_fewest_presses);
  RUN_TEST(test_hint_costs_the_rainbow_whether_followed_or_not);
  RUN_TEST(test_no_hint_just_before_30_seconds_leaves_the_rainbow);
  RUN_TEST(
      test_corners_open_the_menu_at_any_moment_and_lights_out_starts_afresh);
  RUN_TEST(
      test_lights_out_starts_afresh_after_the_menu_closes_without_a_choice);
  RUN_TEST(test_lights_out_can_be_chosen_from_another_mode);
  return UNITY_END();
}
