#include "../FloodToy.h"
#include "../RunChecks.h"

void setUp() {}
void tearDown() {}

void test_area_breathes_from_a_corner_and_all_other_keys_are_steady() {
  uint8_t startsIn[KEY_COUNT] = {};
  for (uint32_t seed = 0; seed < 60; seed++) {
    FloodToy t(seed, 0xFFFFF800u);  // the clock wraps during the second breath
    const Grid grid = t.read();
    // All connected Keys of one color, and a corner among them.
    Grid regrown = grid;
    bool hasCorner = false;
    for (uint8_t corner : CORNERS) {
      if (!has(grid.area, corner)) continue;
      hasCorner = true;
      startsIn[corner]++;
      regrown.area = 1 << corner;
      regrown.press(corner);
      TEST_ASSERT_EQUAL_HEX16(grid.area, regrown.area);
    }
    TEST_ASSERT_TRUE(hasCorner);
    for (uint16_t elapsed = BREATH_MS / 2; elapsed < 3 * BREATH_MS; elapsed++) {
      // As deep as 10%, and once per breath.
      checkGrid(t, grid, breathLevel(elapsed));
      t.wait(1);
    }
  }
  for (uint8_t corner : CORNERS) {
    TEST_ASSERT_GREATER_THAN_UINT8(7, startsIn[corner]);
  }
}

// A Key for which a press counts, or does not, from a given one on. Returns
// KEY_COUNT if there is none.
static uint8_t findKey(const Grid &grid, bool counts, uint8_t from) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const uint8_t key = (from + i) % KEY_COUNT;
    if (Grid(grid).press(key) == counts) return key;
  }
  return KEY_COUNT;
}

void test_any_key_of_a_touching_color_lets_the_area_take_it_in() {
  uint16_t farKeys = 0;
  uint16_t patches = 0;
  for (uint32_t seed = 0; seed < 40; seed++) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      FloodToy t(seed);
      Grid grid = t.read();
      const Keys before = grid.area;
      const bool isFar = !grid.touches(key, grid.colors[key]);
      if (!grid.press(key)) continue;
      farKeys += isFar;
      // Some Keys did not touch the Area before.
      for (uint8_t other = 0; other < KEY_COUNT; other++) {
        bool touched = has(before, other) || !has(grid.area, other);
        for (uint8_t i = 0; i < KEY_COUNT; i++) {
          touched |= has(before, i) && distanceSquared(i, other) == 1;
        }
        patches += !touched;
      }
      t.tap(key);
      t.wait(SPREAD_MS);
      checkGrid(t, grid, 1);  // all of it, and at its brightest
      t.wait(BREATH_MS / 2);
      checkGrid(t, grid, 0.1);
      t.wait(BREATH_MS / 2);
      checkGrid(t, grid, 1);
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT16(50, farKeys);
  TEST_ASSERT_GREATER_THAN_UINT16(50, patches);
}

// The only corner in the Area, or KEY_COUNT if it has several.
static uint8_t onlyCorner(const Grid &grid) {
  uint8_t only = KEY_COUNT;
  for (uint8_t corner : CORNERS) {
    if (!has(grid.area, corner)) continue;
    if (only != KEY_COUNT) return KEY_COUNT;
    only = corner;
  }
  return only;
}

void test_new_color_spreads_through_the_area_from_its_corner() {
  uint8_t spreads = 0;
  for (uint32_t seed = 0; seed < 100; seed++) {
    FloodToy t(seed, 0xFFFFFC80u);  // the clock wraps while it spreads
    const Grid before = t.read();
    const uint8_t corner = onlyCorner(before);
    if (corner == KEY_COUNT) continue;
    spreads++;
    t.wait(100);
    const uint8_t pressed = findKey(before, true, seed);
    Grid after = before;
    after.press(pressed);
    t.tap(pressed);
    uint16_t reachedAt[KEY_COUNT] = {};
    bool reached[KEY_COUNT] = {};
    for (uint16_t elapsed = 0; elapsed <= SPREAD_MS; elapsed++) {
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        if (!has(before.area, key)) {
          // Also if the Area has just taken it in, as it had the color before.
          assertColor(before.colors[key], t.key(key));
          continue;
        }
        if (!reached[key] && t.key(key) == after.colors[key]) {
          reached[key] = true;
          reachedAt[key] = elapsed;
        }
        if (reached[key]) {
          assertColor(after.colors[key], t.key(key));
        } else {
          // The old color breathes on until then.
          const double level = breathLevel(BREATH_MS / 2 + 100 + elapsed);
          TEST_ASSERT_TRUE(
              fabs(brightness(before.colors[key], t.key(key)) - level) < 0.01);
        }
      }
      if (elapsed < SPREAD_MS) t.wait(1);
    }
    for (uint8_t a = 0; a < KEY_COUNT; a++) {
      TEST_ASSERT_EQUAL(has(before.area, a), reached[a]);
      for (uint8_t b = 0; b < KEY_COUNT; b++) {
        if (reached[a] && reached[b] &&
            distanceSquared(corner, a) < distanceSquared(corner, b)) {
          TEST_ASSERT_LESS_THAN_UINT16(reachedAt[b], reachedAt[a]);
        }
      }
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT8(30, spreads);
}

// Whether a Key shows this color, be it at full strength or as dark as the Area
// gets.
static bool showsColor(const FloodToy &t, uint8_t key, const Color &full) {
  const Color shown = t.key(key);
  const double level = static_cast<double>(strength(shown)) / strength(full);
  return level > 0.05 && fabs(full.r * level - shown.r) <= 1 &&
         fabs(full.g * level - shown.g) <= 1 &&
         fabs(full.b * level - shown.b) <= 1;
}

// Solves a Puzzle with this much time between the presses, and checks every
// millisecond that no Key goes back to an older color, and that each color or a
// later one has reached the whole Area in time.
static void checkQuickPresses(FloodToy &t, uint32_t gap) {
  std::vector<Grid> grids = {t.read()};  // at first and after each press
  const std::vector<uint8_t> solution = grids[0].solution();
  // All corners at once would open the Menu.
  uint8_t corners = 0;
  for (uint8_t corner : CORNERS) {
    corners += std::count(solution.begin(), solution.end(), corner);
  }
  if (corners == 4) return;

  size_t latest[KEY_COUNT] = {};  // the press whose color each Key shows
  const uint32_t lastAt = (solution.size() - 1) * gap;
  for (uint32_t elapsed = 0; elapsed < lastAt + SPREAD_MS + STILL_MS;
       elapsed++) {
    while (grids.size() <= solution.size() &&
           elapsed >= (grids.size() - 1) * gap) {
      const uint8_t pressed = solution[grids.size() - 1];
      Grid next = grids.back();
      TEST_ASSERT_TRUE(next.press(pressed));
      grids.push_back(next);
      t.tap(pressed);
    }
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      // A color may come up again, so skip those this Key showed before.
      size_t &shown = latest[key];
      while (shown < grids.size() &&
             !showsColor(t, key, grids[shown].colors[key])) {
        shown++;
      }
      TEST_ASSERT_TRUE_MESSAGE(shown < grids.size(), "an older color");
      // Of the presses that are long enough ago, the latest one.
      size_t due = 0;
      while (due + 1 < grids.size() && elapsed >= due * gap + SPREAD_MS) due++;
      bool isInTime = false;
      for (size_t i = due; i < grids.size(); i++) {
        isInTime |= showsColor(t, key, grids[i].colors[key]);
      }
      TEST_ASSERT_TRUE_MESSAGE(isInTime, "too late");
      if (elapsed >= lastAt + SPREAD_MS) {
        assertColor(grids.back().colors[key], t.key(key));
      }
    }
    t.wait(1);
  }
  // Every press counted, as the Puzzle is solved with the fewest.
  checkRainbowRipple(t, solution.back(), {}, 0);
}

void test_presses_count_at_once_while_colors_are_spreading() {
  for (uint32_t gap : {0, 1, 10, 40, 100, 200, 249, 400}) {
    for (uint32_t seed = 0; seed < 12; seed++) {
      FloodToy t(seed);
      t.playOn(seed);
      checkQuickPresses(t, gap);
    }
  }
}

void test_any_presses_that_count_lead_to_a_single_color() {
  for (uint32_t seed = 0; seed < 300; seed++) {
    FloodToy t(seed);
    Grid grid = t.read();
    uint8_t presses = 0;
    while (grid.area != ALL) {
      const uint8_t key = findKey(grid, true, seed + 5 * presses);
      TEST_ASSERT_LESS_THAN_UINT8(KEY_COUNT, key);
      grid.press(key);
      t.tap(key);
      t.wait(SPREAD_MS);
      checkGrid(t, grid, 1);
      presses++;
    }
    TEST_ASSERT_LESS_THAN_UINT8(KEY_COUNT, presses);
  }
}

// Checks that only these Keys are dark, and all others as on a toy where they
// were not pressed.
static void checkDark(const FloodToy &untouched, const FloodToy &t, Keys dark) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    assertColor(has(dark, key) ? OFF : untouched.key(key), t.key(key));
  }
}

// Waits on both toys, checking this every millisecond.
static void waitWithDark(FloodToy &untouched, FloodToy &t, Keys dark,
                         uint32_t duration) {
  for (uint32_t i = 0; i < duration; i++) {
    checkDark(untouched, t, dark);
    untouched.wait(1);
    t.wait(1);
  }
}

void test_presses_that_would_gain_nothing_only_turn_their_key_dark() {
  uint16_t onOtherColors = 0;
  for (uint32_t seed = 0; seed < 60; seed++) {
    FloodToy t(seed, 0xFFFFFC80u);  // the clock wraps while a Key is dark
    FloodToy untouched(seed, 0xFFFFFC80u);
    const Grid grid = t.read();
    untouched.read();
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if (Grid(grid).press(key)) continue;
      onOtherColors += grid.colors[key] != grid.areaColor();
      t.tap(key);
      waitWithDark(untouched, t, 1 << key, NO_EFFECT_MS);
      waitWithDark(untouched, t, 0, 20);
    }
    waitWithDark(untouched, t, 0, 1000);
  }
  TEST_ASSERT_GREATER_THAN_UINT16(10, onOtherColors);
}

void test_each_press_without_effect_has_its_own_dark_moment() {
  const uint32_t gap = 100;
  for (uint32_t seed = 0; seed < 20; seed++) {
    FloodToy t(seed);
    FloodToy untouched(seed);
    const Grid grid = t.read();
    untouched.read();
    const uint8_t first = findKey(grid, false, 0);
    const uint8_t second = findKey(grid, false, first + 1);
    if (first == second) continue;
    t.tap(first);
    waitWithDark(untouched, t, 1 << first, gap);
    t.tap(second);
    waitWithDark(untouched, t, 1 << first | 1 << second, NO_EFFECT_MS - gap);
    waitWithDark(untouched, t, 1 << second, gap - 10);
    // The same Key again, which stays dark for the whole time from now on.
    t.tap(second);
    waitWithDark(untouched, t, 1 << second, NO_EFFECT_MS);
    waitWithDark(untouched, t, 0, 100);
  }
}

void test_press_without_effect_is_shown_while_a_color_is_spreading() {
  for (uint32_t seed = 0; seed < 40; seed++) {
    FloodToy t(seed);
    FloodToy untouched(seed);
    Grid grid = t.read();
    untouched.read();
    // Dark when the new color comes.
    const uint8_t early = findKey(grid, false, seed);
    t.tap(early);
    waitWithDark(untouched, t, 1 << early, NO_EFFECT_MS / 2);
    const uint8_t counted = findKey(grid, true, seed);
    grid.press(counted);
    t.tap(counted);
    untouched.tap(counted);
    waitWithDark(untouched, t, 1 << early, NO_EFFECT_MS / 2);
    // The Key that was just taken in belongs to the Area now.
    t.tap(counted);
    waitWithDark(untouched, t, 1 << counted, NO_EFFECT_MS);
    waitWithDark(untouched, t, 0, BREATH_MS);
  }
}

// Starts at the last moment of a ripple.
static void checkNextPuzzleAfterPause(FloodToy &t) {
  t.wait(1);
  t.waitInTheDark(PAUSE_MS - 1);
  t.wait(1);
  for (uint8_t key = 0; key < KEY_COUNT; key++) rainbowPosition(t.key(key));
}

// Checks what follows when a Puzzle was solved right now by pressing this Key
// last, which gave the grid this color.
static void checkSolved(FloodToy &t, uint8_t last, const Color &color,
                        bool isRainbow) {
  t.wait(SPREAD_MS);
  for (uint16_t elapsed = 0; elapsed < STILL_MS; elapsed++) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      assertColor(color, t.key(key));
    }
    t.wait(1);
  }
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (key != last) assertColor(OFF, t.key(key));
  }
  if (isRainbow) {
    checkRainbowRipple(t, last, {}, 0);
  } else {
    checkGreenRipple(t, last);
  }
  checkNextPuzzleAfterPause(t);
}

// Solves the Puzzle that has just appeared with the fewest presses, and checks
// what follows.
static void checkRainbow(FloodToy &t) {
  const Grid grid = t.read();
  const uint8_t last = t.pressAll(grid.solution());
  checkSolved(t, last, grid.colors[last], true);
}

void test_solving_with_the_fewest_presses_plays_a_rainbow_ripple() {
  for (uint32_t seed = 0; seed < 5; seed++) {
    FloodToy t(seed, 0xFFFFFB00u);  // the clock wraps while the grid is still
    for (uint8_t i = 0; i < 14; i++) checkRainbow(t);
  }
}

// Keys that solve a Puzzle in too many presses, all of which count. Returns
// none if there is no such way, as in a few of the easy Puzzles.
static std::vector<uint8_t> detour(const Grid &grid) {
  const size_t fewest = grid.solution().size();
  // Rather with a press that brings the player no closer than with a later one.
  for (bool isLater : {false, true}) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      Grid pressed = grid;
      if (!pressed.press(key)) continue;
      std::vector<uint8_t> keys =
          isLater ? detour(pressed) : pressed.solution();
      if (keys.empty() || keys.size() < fewest) continue;
      keys.insert(keys.begin(), key);
      return keys;
    }
  }
  return {};
}

void test_solving_with_a_detour_plays_a_green_ripple() {
  uint8_t detours = 0;
  for (uint32_t seed = 0; seed < 60; seed++) {
    FloodToy t(seed);
    t.playOn(seed % 12);
    const Grid grid = t.read();
    const std::vector<uint8_t> keys = detour(grid);
    if (keys.empty()) continue;
    const uint8_t last = t.pressAll(keys);
    checkSolved(t, last, grid.colors[last], false);
    // Only for that Puzzle.
    checkRainbow(t);
    detours++;
  }
  TEST_ASSERT_GREATER_THAN_UINT8(20, detours);
}

static bool isSame(const Grid &one, const Grid &other) {
  return one.area == other.area &&
         std::equal(one.colors, one.colors + KEY_COUNT, other.colors);
}

void test_puzzle_solved_with_a_detour_comes_back_once() {
  uint8_t detours[2] = {};  // in the first try, by how the second one goes
  for (uint32_t seed = 0; seed < 60; seed++) {
    FloodToy t(seed, 0xFFFFF000u);  // the clock wraps in some of the first
    t.playOn(seed / 2 % 12);
    const Grid grid = t.read();
    const std::vector<uint8_t> keys = detour(grid);
    if (keys.empty()) continue;
    uint8_t last = t.pressAll(keys);
    checkSolved(t, last, grid.colors[last], false);
    // As if it had just appeared for the first time.
    const uint32_t appeared = t.now;
    TEST_ASSERT_TRUE_MESSAGE(isSame(grid, t.read()), "not the same Puzzle");
    checkGrid(t, grid, breathLevel(t.now - appeared));
    const bool isPerfect = seed % 2;
    last = t.pressAll(isPerfect ? grid.solution() : keys);
    checkSolved(t, last, grid.colors[last], isPerfect);
    TEST_ASSERT_FALSE_MESSAGE(isSame(grid, t.read()), "a third try");
    detours[isPerfect]++;
  }
  TEST_ASSERT_GREATER_THAN_UINT8(10, detours[false]);
  TEST_ASSERT_GREATER_THAN_UINT8(10, detours[true]);
}

void test_second_try_looks_exactly_like_the_first() {
  // Many of the easy Puzzles, as some of their Areas start with two corners.
  for (uint32_t seed = 0; seed < 100; seed++) {
    FloodToy first(seed);
    FloodToy second(seed);
    for (FloodToy *toy : {&first, &second}) toy->playOn(seed % 4);
    const std::vector<uint8_t> keys = detour(second.read());
    if (keys.empty()) continue;
    second.pressAll(keys);
    second.wait(SECOND_TRY_AFTER_MS);
    const std::vector<uint8_t> solution = first.read().solution();
    second.wait(BREATH_MS / 2);
    // This includes the corner from which the colors spread.
    for (uint8_t key : solution) {
      first.tap(key);
      second.tap(key);
      for (uint32_t elapsed = 0; elapsed < 2 * SPREAD_MS; elapsed++) {
        assertSameFrame(first, second);
        first.wait(1);
        second.wait(1);
      }
    }
  }
}

void test_presses_that_would_gain_nothing_are_not_counted() {
  for (uint32_t seed = 0; seed < 30; seed++) {
    FloodToy t(seed);
    t.playOn(seed % 12);
    Grid grid = t.read();
    const Color lastColor = grid.colors[grid.solution().back()];
    uint8_t last = KEY_COUNT;
    for (uint8_t key : grid.solution()) {
      for (uint8_t from : {0, 7}) {
        t.tap(findKey(grid, false, from));
        t.settle();
      }
      t.tap(key);
      if (grid.press(key) && grid.area != ALL) t.settle();
      last = key;
    }
    checkSolved(t, last, lastColor, true);
  }
}

void test_puzzles_get_more_colors_and_longer_solutions() {
  uint16_t lengths[KEY_COUNT] = {};  // of those that may vary
  uint16_t varied = 0;
  for (uint32_t seed = 0; seed < 60; seed++) {
    FloodToy t(seed);
    for (uint8_t solved = 0; solved < 20; solved++) {
      const Grid grid = t.read();
      const std::vector<uint8_t> solution = grid.solution();
      const Difficulty difficulty = difficultyAfter(solved);
      TEST_ASSERT_EQUAL(difficulty.colors, grid.palette().size());
      TEST_ASSERT_GREATER_OR_EQUAL(difficulty.fewest, solution.size());
      TEST_ASSERT_LESS_OR_EQUAL(difficulty.most, solution.size());
      if (difficulty.fewest != difficulty.most) {
        lengths[solution.size()]++;
        varied++;
      }
      t.pressAll(solution);
      t.wait(NEXT_PUZZLE_AFTER_MS);
    }
  }
  const Difficulty last = DIFFICULTIES[5];
  const uint16_t share = varied / (last.most - last.fewest + 1);
  for (uint8_t length = last.fewest; length <= last.most; length++) {
    TEST_ASSERT_UINT16_WITHIN(share / 5, share, lengths[length]);
  }
}

void test_second_tries_do_not_make_the_next_puzzles_harder() {
  uint16_t detours = 0;
  for (uint32_t seed = 0; seed < 20; seed++) {
    FloodToy t(seed);
    for (uint8_t solved = 0; solved < 14; solved++) {
      const Grid grid = t.read();
      const size_t fewest = grid.solution().size();
      const Difficulty difficulty = difficultyAfter(solved);
      TEST_ASSERT_EQUAL(difficulty.colors, grid.palette().size());
      TEST_ASSERT_GREATER_OR_EQUAL(difficulty.fewest, fewest);
      TEST_ASSERT_LESS_OR_EQUAL(difficulty.most, fewest);
      const std::vector<uint8_t> keys = detour(grid);
      if (keys.empty()) {
        t.pressAll(grid.solution());
        t.wait(NEXT_PUZZLE_AFTER_MS);
        continue;
      }
      detours++;
      t.pressAll(keys);
      t.wait(SECOND_TRY_AFTER_MS);
      t.playOn(1);
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT16(200, detours);
}

void test_each_puzzle_has_new_colors_that_are_far_apart() {
  // For three to six colors. From some starts on the rainbow, more is not
  // possible. Even six are farther apart than the first colors of Pairs.
  static const double FARTHEST[] = {29, 25.5, 22, 18};
  bool seen[RAINBOW_LENGTH] = {};
  for (uint32_t seed = 0; seed < 100; seed++) {
    FloodToy t(seed);
    std::vector<Color> previous;
    for (uint8_t solved = 0; solved < 12; solved++) {
      const Grid grid = t.read();
      const std::vector<Color> palette = grid.palette();
      bool isNew = false;
      for (size_t i = 0; i < palette.size(); i++) {
        seen[rainbowPosition(palette[i])] = true;
        isNew |= std::find(previous.begin(), previous.end(), palette[i]) ==
                 previous.end();
        for (size_t j = 0; j < i; j++) {
          TEST_ASSERT_TRUE_MESSAGE(perceivedDistance(palette[i], palette[j]) >
                                       FARTHEST[palette.size() - 3],
                                   "too similar");
        }
      }
      TEST_ASSERT_TRUE_MESSAGE(isNew, "the same colors again");
      previous = palette;
      t.pressAll(grid.solution());
      t.wait(NEXT_PUZZLE_AFTER_MS);
    }
  }
  TEST_ASSERT_EQUAL(RAINBOW_LENGTH,
                    std::count(seen, seen + RAINBOW_LENGTH, true));
}

void test_presses_are_ignored_until_the_next_puzzle_appears() {
  FloodToy t(1);
  FloodToy untouched(1);
  for (FloodToy *toy : {&t, &untouched}) {
    toy->pressAll(toy->read().solution());
    toy->settle();  // as the Key pressed last
    toy->settle();
  }
  // Not up to the very end, as the last presses take effect after settling.
  checkPressesIgnored(t, untouched,
                      NEXT_PUZZLE_AFTER_MS - 3 * Toy::DEBOUNCE_MS);
  t.settle();
  untouched.settle();
  assertSameFrame(untouched, t);
  // They did not count either.
  checkRainbow(t);
}

void test_press_counts_before_an_update_has_shown_the_next_puzzle() {
  FloodToy ahead(1);
  ahead.playOn(1);
  Grid grid = ahead.read();
  FloodToy t(1);
  t.pressAll(t.read().solution());
  t.wait(NEXT_PUZZLE_AFTER_MS - 1);
  t.now++;
  const uint8_t key = findKey(grid, true, 0);
  t.tap(key);
  grid.press(key);
  t.wait(SPREAD_MS);
  checkGrid(t, grid, 1);
}

void test_press_counts_before_an_update_has_shown_the_second_try() {
  FloodToy t(1);
  t.playOn(8);
  Grid grid = t.read();
  t.pressAll(detour(grid));
  t.wait(SECOND_TRY_AFTER_MS - 1);
  t.now++;
  const uint8_t key = findKey(grid, true, 0);
  t.tap(key);
  grid.press(key);
  t.wait(SPREAD_MS);
  checkGrid(t, grid, 1);
}

void test_what_is_shown_does_not_depend_on_how_often_the_toy_is_updated() {
  for (uint32_t step : {7, 90, 299, 450, 1300, 2000, 5000}) {
    FloodToy often(step);
    FloodToy rarely(step);
    for (FloodToy *toy : {&often, &rarely}) {
      toy->playOn(4);
      const Grid grid = toy->read();
      toy->tap(findKey(grid, false, 0));
      // Followed by a Second Try for some of the steps.
      toy->pressAll(step % 2 ? grid.solution() : detour(grid));
    }
    for (uint32_t waited = 0; waited < 5000; waited += step) {
      for (uint32_t i = 0; i < step; i++) often.wait(1);
      rarely.wait(step);
      assertSameFrame(often, rarely);
    }
  }
}

// What the wait for a Hint counts from, and what the breath of the Area does.
// At first, both are when the Puzzle appeared.
struct Since {
  uint32_t lastPress;
  uint32_t breath;
};

// Waits until half a breath into the Hint, where it is white. Checks that the
// grid is as usual until it begins, and returns its Key.
static uint8_t awaitHint(FloodToy &t, const Grid &grid, const Since &since) {
  const uint32_t begin = since.lastPress + HINT_AFTER_MS;
  t.wait(SPREAD_MS);  // the last press may still show for that long
  while (begin - t.now > 500) {
    t.wait(500);
    checkGrid(t, grid, breathLevel(t.now - since.breath));
  }
  while (true) {
    checkGrid(t, grid, breathLevel(t.now - since.breath));
    if (t.now == begin) break;  // it begins with the color of the Key
    t.wait(1);
  }
  t.wait(HINT_BREATH_MS / 2);
  Grid shown = grid;
  uint8_t hinted = KEY_COUNT;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (has(grid.area, key) || t.key(key) == grid.colors[key]) continue;
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, hinted, "a second Hint");
    hinted = key;
    shown.colors[key] = t.key(key);
  }
  TEST_ASSERT_TRUE_MESSAGE(hinted != KEY_COUNT, "no Hint");
  checkGrid(t, shown, breathLevel(t.now - since.breath));
  TEST_ASSERT_TRUE_MESSAGE(grid.touches(hinted, grid.colors[hinted]),
                           "does not touch the Area");
  Grid pressed = grid;
  pressed.press(hinted);
  TEST_ASSERT_EQUAL_MESSAGE(grid.solution().size() - 1,
                            pressed.solution().size(), "not the fewest");
  const Color white = t.key(hinted);
  assertColor({white.r, white.r, white.r}, white);
  TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(85, white.r, "not the brightest");
  TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(150, white.r, "draws too much current");
  return hinted;
}

void test_hint_breathes_on_one_key_until_a_press() {
  for (uint32_t seed = 0; seed < 12; seed++) {
    FloodToy t(seed, 0xFFFF0000u);  // the clock wraps in the last Puzzles
    t.playOn(seed);
    const Since since = {t.now, t.now};
    Grid grid = t.read();
    const uint8_t hinted = awaitHint(t, grid, since);
    const Color look = grid.colors[hinted];
    const Color white = t.key(hinted);
    Color previous = white;
    for (uint32_t elapsed = HINT_BREATH_MS / 2 + 1; elapsed < 40000;
         elapsed++) {
      t.wait(1);
      const Color shown = t.key(hinted);
      if (elapsed % HINT_BREATH_MS == 0) assertColor(look, shown);
      if (elapsed % HINT_BREATH_MS == HINT_BREATH_MS / 2) {
        assertColor(white, shown);
      }
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(2, previous.r, shown.r, "abrupt");
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(2, previous.g, shown.g, "abrupt");
      TEST_ASSERT_UINT8_WITHIN_MESSAGE(2, previous.b, shown.b, "abrupt");
      previous = shown;
      grid.colors[hinted] = shown;  // as all other Keys look as usual
      checkGrid(t, grid, breathLevel(t.now - since.breath));
    }
  }
}

// Presses a Key while playing, or while there is a Hint.
static void pressAndNote(FloodToy &t, Grid &grid, Since &since, uint8_t key) {
  t.tap(key);
  since.lastPress = t.now;
  if (grid.press(key)) since.breath = t.now + SPREAD_MS;
}

void test_press_ends_the_hint_and_acts_as_usual() {
  uint8_t withoutEffect = 0;
  for (uint8_t pressed = 0; pressed < KEY_COUNT; pressed++) {
    FloodToy t(pressed);
    t.playOn(5);
    Since since = {t.now, t.now};
    Grid grid = t.read();
    awaitHint(t, grid, since);
    withoutEffect += !Grid(grid).press(pressed);
    pressAndNote(t, grid, since, pressed);
    // Which checks that the grid is as usual for 30 seconds from here on.
    awaitHint(t, grid, since);
  }
  TEST_ASSERT_GREATER_THAN_UINT8(2, withoutEffect);
  TEST_ASSERT_LESS_THAN_UINT8(KEY_COUNT - 2, withoutEffect);
}

void test_any_press_puts_off_the_hint() {
  FloodToy t(1);
  t.playOn(8);
  Since since = {t.now, t.now};
  Grid grid = t.read();
  // So that a Hint the press did not put off would be at its whitest when the
  // grid is checked before the next press.
  const uint32_t pause = HINT_AFTER_MS - HINT_BREATH_MS / 4;
  for (bool counts : {false, true, false, false, true}) {
    t.wait(since.lastPress + pause - t.now);
    checkGrid(t, grid, breathLevel(t.now - since.breath));
    pressAndNote(t, grid, since, findKey(grid, counts, 0));
  }
  awaitHint(t, grid, since);
}

void test_following_hints_solves_any_puzzle_in_the_fewest_presses() {
  for (uint32_t seed = 0; seed < 60; seed++) {
    FloodToy t(seed);
    t.playOn(seed % 15);
    Since since = {t.now, t.now};
    Grid grid = t.read();
    for (uint8_t detour = 0; detour < seed % 4; detour++) {
      const uint8_t key = findKey(grid, true, seed + 5 * detour);
      Grid pressed = grid;
      pressed.press(key);
      if (pressed.area == ALL) break;
      t.settle();
      pressAndNote(t, grid, since, key);
    }
    // Each is checked to bring the player one press closer.
    while (grid.area != ALL) {
      pressAndNote(t, grid, since, awaitHint(t, grid, since));
    }
  }
}

void test_hint_costs_the_rainbow_whether_followed_or_not() {
  for (uint8_t i = 0; i < 24; i++) {
    FloodToy t(i);
    t.playOn(i / 2);
    Since since = {t.now, t.now};
    Grid grid = t.read();
    const uint8_t hinted = awaitHint(t, grid, since);
    if (i % 2) {
      pressAndNote(t, grid, since, hinted);
      t.settle();
    }
    // Ends it with the fewest presses either way.
    const uint8_t last = t.pressAll(grid.solution());
    checkSolved(t, last, grid.colors[last], false);
    checkRainbow(t);  // only for that Puzzle
  }
}

void test_hint_in_the_first_try_costs_the_second_try() {
  uint8_t detours = 0;
  for (uint8_t i = 0; i < 24; i++) {
    FloodToy t(i);
    t.playOn(i / 2);
    Since since = {t.now, t.now};
    Grid grid = t.read();
    const Grid first = grid;
    const std::vector<uint8_t> keys = detour(grid);
    if (keys.empty()) continue;
    // The Hint comes before the first press or after it.
    if (i % 2) awaitHint(t, grid, since);
    pressAndNote(t, grid, since, keys[0]);
    if (i % 2 == 0) awaitHint(t, grid, since);
    t.settle();
    const uint8_t last = t.pressAll({keys.begin() + 1, keys.end()});
    checkSolved(t, last, grid.colors[last], false);
    TEST_ASSERT_FALSE(isSame(first, t.read()));
    detours++;
  }
  TEST_ASSERT_GREATER_THAN_UINT8(10, detours);
}

void test_hint_in_the_second_try_costs_its_rainbow() {
  uint8_t detours = 0;
  for (uint8_t i = 0; i < 12; i++) {
    FloodToy t(i);
    t.playOn(i);
    const Grid grid = t.read();
    const std::vector<uint8_t> keys = detour(grid);
    if (keys.empty()) continue;
    uint8_t last = t.pressAll(keys);
    checkSolved(t, last, grid.colors[last], false);
    const Since since = {t.now, t.now};
    awaitHint(t, grid, since);
    last = t.pressAll(grid.solution());
    checkSolved(t, last, grid.colors[last], false);
    TEST_ASSERT_FALSE(isSame(grid, t.read()));
    detours++;
  }
  TEST_ASSERT_GREATER_THAN_UINT8(5, detours);
}

void test_no_hint_just_before_30_seconds_leaves_the_rainbow() {
  FloodToy t(1);
  const uint32_t appeared = t.now;
  const Grid grid = t.read();
  t.wait(appeared + HINT_AFTER_MS - 1 - t.now);
  const uint8_t last = t.pressAll(grid.solution());
  checkSolved(t, last, grid.colors[last], true);
}

void test_hint_does_not_depend_on_how_often_the_toy_is_updated() {
  for (uint32_t step : {7, 450, 1999, 31000, 47000}) {
    FloodToy often(step);
    FloodToy rarely(step);
    for (uint32_t waited = 0; waited < 50000; waited += step) {
      for (uint32_t i = 0; i < step; i++) often.wait(1);
      rarely.wait(step);
      assertSameFrame(often, rarely);
    }
  }
  // It costs the rainbow even if no update has shown it before the press.
  FloodToy t(1);
  const Grid grid = t.read();
  t.now += HINT_AFTER_MS;
  const uint8_t last = t.pressAll(grid.solution());
  checkSolved(t, last, grid.colors[last], false);
}

// Checks that Flood has just started afresh, by solving three Puzzles.
static void checkFreshStart(FloodToy &t) {
  for (uint8_t solved = 0; solved < 3; solved++) {
    const Grid grid = t.read();
    const std::vector<uint8_t> solution = grid.solution();
    TEST_ASSERT_EQUAL(difficultyAfter(solved).colors, grid.palette().size());
    TEST_ASSERT_EQUAL(difficultyAfter(solved).fewest, solution.size());
    const uint8_t last = t.pressAll(solution);
    checkSolved(t, last, grid.colors[last], true);
  }
}

static void checkMenuAndFreshStart(FloodToy &t) {
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(50);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(FLOOD - 1);
  checkFreshStart(t);
}

void test_corners_open_the_menu_at_any_moment_and_flood_starts_afresh() {
  FloodToy untouched(1);
  untouched.playOn(8);
  checkMenuAndFreshStart(untouched);

  FloodToy begun(1);
  begun.playOn(8);
  begun.tap(findKey(begun.read(), true, 0));
  checkMenuAndFreshStart(begun);

  FloodToy hinted(1);
  hinted.playOn(8);
  const Since since = {hinted.now, hinted.now};
  awaitHint(hinted, hinted.read(), since);
  checkMenuAndFreshStart(hinted);

  // While the last color spreads, while the grid stands still, in the ripple
  // and in the pause after it.
  const uint32_t rippleAt = SPREAD_MS + STILL_MS;
  for (uint32_t elapsed : {SPREAD_MS / 5, SPREAD_MS + 50, rippleAt + 300,
                           rippleAt + RIPPLE_MS + 50}) {
    FloodToy solved(1);
    solved.playOn(8);
    solved.pressAll(solved.read().solution());
    solved.wait(elapsed);
    checkMenuAndFreshStart(solved);
  }
}

void test_flood_starts_afresh_without_a_second_try_pending() {
  // While the last color spreads, while the grid stands still, in the ripple,
  // in the pause after it, and in the Second Try.
  const uint32_t rippleAt = SPREAD_MS + STILL_MS;
  for (uint32_t elapsed :
       {SPREAD_MS / 5, SPREAD_MS + 50, rippleAt + 200,
        rippleAt + GREEN_MS + 50, SECOND_TRY_AFTER_MS + 300}) {
    FloodToy t(1);
    t.playOn(8);
    t.pressAll(detour(t.read()));
    t.wait(elapsed);
    checkMenuAndFreshStart(t);
  }
}

void test_first_puzzle_after_starting_afresh_gets_its_own_second_try() {
  uint8_t detours = 0;
  for (uint32_t seed = 0; seed < 20; seed++) {
    FloodToy t(seed);
    t.playOn(8);
    t.pressAll(detour(t.read()));
    t.wait(SECOND_TRY_AFTER_MS);
    t.openMenu();
    t.tap(FLOOD - 1);
    const Grid grid = t.read();
    const std::vector<uint8_t> keys = detour(grid);
    if (keys.empty()) continue;
    const uint8_t last = t.pressAll(keys);
    checkSolved(t, last, grid.colors[last], false);
    TEST_ASSERT_TRUE(isSame(grid, t.read()));
    detours++;
  }
  TEST_ASSERT_GREATER_THAN_UINT8(5, detours);
}

void test_flood_starts_afresh_after_the_menu_closes_without_a_choice() {
  FloodToy cancelled(1);
  cancelled.playOn(8);
  cancelled.openMenu();
  cancelled.settle();
  cancelled.pressCorners();
  cancelled.settle();
  cancelled.releaseCorners();
  checkFreshStart(cancelled);

  FloodToy timedOut(1);
  timedOut.playOn(8);
  timedOut.openMenu();
  timedOut.wait(Toy::MENU_TIMEOUT_MS);
  checkFreshStart(timedOut);
}

void test_flood_can_be_chosen_from_another_mode() {
  FloodToy t(1);
  t.openMenu();
  t.tap(1);
  t.wait(1000);
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(FLOOD - 1);
  checkFreshStart(t);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_area_breathes_from_a_corner_and_all_other_keys_are_steady);
  RUN_TEST(test_any_key_of_a_touching_color_lets_the_area_take_it_in);
  RUN_TEST(test_new_color_spreads_through_the_area_from_its_corner);
  RUN_TEST(test_presses_count_at_once_while_colors_are_spreading);
  RUN_TEST(test_any_presses_that_count_lead_to_a_single_color);
  RUN_TEST(test_presses_that_would_gain_nothing_only_turn_their_key_dark);
  RUN_TEST(test_each_press_without_effect_has_its_own_dark_moment);
  RUN_TEST(test_press_without_effect_is_shown_while_a_color_is_spreading);
  RUN_TEST(test_solving_with_the_fewest_presses_plays_a_rainbow_ripple);
  RUN_TEST(test_solving_with_a_detour_plays_a_green_ripple);
  RUN_TEST(test_puzzle_solved_with_a_detour_comes_back_once);
  RUN_TEST(test_second_try_looks_exactly_like_the_first);
  RUN_TEST(test_presses_that_would_gain_nothing_are_not_counted);
  RUN_TEST(test_puzzles_get_more_colors_and_longer_solutions);
  RUN_TEST(test_second_tries_do_not_make_the_next_puzzles_harder);
  RUN_TEST(test_each_puzzle_has_new_colors_that_are_far_apart);
  RUN_TEST(test_presses_are_ignored_until_the_next_puzzle_appears);
  RUN_TEST(test_press_counts_before_an_update_has_shown_the_next_puzzle);
  RUN_TEST(test_press_counts_before_an_update_has_shown_the_second_try);
  RUN_TEST(test_what_is_shown_does_not_depend_on_how_often_the_toy_is_updated);
  RUN_TEST(test_hint_breathes_on_one_key_until_a_press);
  RUN_TEST(test_press_ends_the_hint_and_acts_as_usual);
  RUN_TEST(test_any_press_puts_off_the_hint);
  RUN_TEST(test_following_hints_solves_any_puzzle_in_the_fewest_presses);
  RUN_TEST(test_hint_costs_the_rainbow_whether_followed_or_not);
  RUN_TEST(test_hint_in_the_first_try_costs_the_second_try);
  RUN_TEST(test_hint_in_the_second_try_costs_its_rainbow);
  RUN_TEST(test_no_hint_just_before_30_seconds_leaves_the_rainbow);
  RUN_TEST(test_hint_does_not_depend_on_how_often_the_toy_is_updated);
  RUN_TEST(test_corners_open_the_menu_at_any_moment_and_flood_starts_afresh);
  RUN_TEST(test_flood_starts_afresh_without_a_second_try_pending);
  RUN_TEST(test_first_puzzle_after_starting_afresh_gets_its_own_second_try);
  RUN_TEST(test_flood_starts_afresh_after_the_menu_closes_without_a_choice);
  RUN_TEST(test_flood_can_be_chosen_from_another_mode);
  return UNITY_END();
}
