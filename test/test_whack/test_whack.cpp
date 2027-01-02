#include <algorithm>
#include <initializer_list>

#include "../WhackToy.h"

void setUp() {}
void tearDown() {}

// What a Key shows this long after it lit up.
static Color dimmed(const Color &full, uint32_t elapsed, uint32_t litMs) {
  const double level = 1 - (1 - DIMMEST_LEVEL) * elapsed / litMs;
  return {static_cast<uint8_t>(lround(full.r * level)),
          static_cast<uint8_t>(lround(full.g * level)),
          static_cast<uint8_t>(lround(full.b * level))};
}

static void assertSimilarColor(const Color &expected, const Color &actual) {
  TEST_ASSERT_UINT8_WITHIN_MESSAGE(1, expected.r, actual.r, "red");
  TEST_ASSERT_UINT8_WITHIN_MESSAGE(1, expected.g, actual.g, "green");
  TEST_ASSERT_UINT8_WITHIN_MESSAGE(1, expected.b, actual.b, "blue");
}

void test_first_mole_lights_up_after_a_dark_pause_of_one_second() {
  WhackToy t(1, 0xFFFFFE00u);  // the clock wraps around after 512 ms
  t.waitInTheDark(OPENING_PAUSE_MS - 1);
  t.wait(1);
  assertColor(MOLE, t.key(t.litKey()));
}

void test_mole_dims_evenly_to_a_fifth_and_then_goes_dark() {
  WhackToy t(1);
  const uint8_t mole = t.waitForNextKey();
  for (uint32_t elapsed = 0; elapsed < FIRST_LIT_MS; elapsed++) {
    assertSimilarColor(dimmed(MOLE, elapsed, FIRST_LIT_MS), t.key(mole));
    t.wait(1);
  }
  assertColor(OFF, t.key(mole));
}

void test_keys_light_up_faster_and_for_a_shorter_time_with_every_hit() {
  double shortest = 1;  // intervals, compared to the average one
  double longest = 1;
  double sum = 0;
  uint16_t count = 0;
  for (uint8_t hits = 0; hits < MOLES; hits += 3) {  // up to the last one
    for (uint32_t seed : {1, 2, 3, 4}) {
      WhackToy t(seed, 0xFFFFE000u);  // the clock wraps during the Runs
      playTo(t, hits);
      const uint8_t first = t.waitForNextKey();
      const uint32_t litUpAt = t.now;
      t.waitForNextKey();
      const double interval =
          static_cast<double>(t.now - litUpAt) / intervalAfter(hits);
      shortest = std::min(shortest, interval);
      longest = std::max(longest, interval);
      sum += interval;
      count++;
      while (t.isLit(first)) t.wait(1);
      TEST_ASSERT_UINT32_WITHIN_MESSAGE(1, litMsAfter(hits), t.now - litUpAt,
                                        "lit time");
    }
  }
  // An interval is a whole number of milliseconds.
  TEST_ASSERT_TRUE(shortest > 1 - INTERVAL_VARIATION - 0.01);
  TEST_ASSERT_TRUE(shortest < 1 - INTERVAL_VARIATION + 0.05);
  TEST_ASSERT_TRUE(longest < 1 + INTERVAL_VARIATION + 0.01);
  TEST_ASSERT_TRUE(longest > 1 + INTERVAL_VARIATION - 0.05);
  TEST_ASSERT_TRUE_MESSAGE(fabs(sum / count - 1) < 0.06, "average");
}

void test_hits_do_not_change_when_the_next_key_lights_up() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    WhackToy untouched(seed);
    untouched.waitForNextKey();
    untouched.waitForNextKey();
    for (uint32_t reaction : {1, 150, 340}) {
      WhackToy t(seed);
      const uint8_t mole = t.waitForNextKey();
      t.wait(reaction);
      t.tap(mole);
      t.waitForNextKey();
      TEST_ASSERT_EQUAL_UINT32(untouched.now, t.now);
    }
  }
}

void test_key_keeps_the_time_it_was_given_when_it_lit_up() {
  WhackToy t(1);
  const uint8_t first = t.waitForNextKey();
  const uint32_t litUpAt = t.now;
  t.tap(t.waitForNextKey());
  while (t.isLit(first)) t.wait(1);
  TEST_ASSERT_EQUAL_UINT32(FIRST_LIT_MS, t.now - litUpAt);
}

// Checks that only this Key flashes, from right now on, and then is dark. The
// Moles on other Keys go on.
static void checkHitFlash(WhackToy &t, uint8_t hit) {
  bool others[KEY_COUNT];
  for (uint8_t i = 0; i < KEY_COUNT; i++) others[i] = t.isMole(i);
  TEST_ASSERT_TRUE_MESSAGE(t.dimmestMole() != KEY_COUNT, "no other Mole");
  for (uint32_t elapsed = 0; elapsed < HIT_FLASH_MS; elapsed++) {
    checkBrightWhite(t.key(hit));
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (i == hit) continue;
      if (others[i]) TEST_ASSERT_TRUE(t.isMole(i));
      if (!t.isMole(i)) assertColor(OFF, t.key(i));  // or a new one
    }
    t.wait(1);
  }
  assertColor(OFF, t.key(hit));
}

void test_hit_mole_flashes_white_and_goes_dark() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    WhackToy t(seed);
    const uint8_t first = t.waitForNextKey();
    t.waitForNextKey();
    t.tap(first);
    checkHitFlash(t, first);
  }
}

void test_press_less_than_100_ms_after_a_mole_went_dark_is_a_hit() {
  for (uint32_t late : {0u, 1u, LATE_MS - 1}) {
    WhackToy t(1, 0u - OPENING_PAUSE_MS - FIRST_LIT_MS);
    const uint8_t first = t.waitForNextKey();
    t.wait(FIRST_LIT_MS);
    if (late > 0) t.wait(late);
    assertColor(OFF, t.key(first));
    t.tap(first);
    checkHitFlash(t, first);
  }
}

// Of a player who hits some Moles, and lets others and the Traps go dark, over
// many Runs. Passes on every frame.
template <typename Check>
static void watchManyRuns(Check check) {
  for (uint32_t seed = 0; seed < 100; seed++) {
    WhackToy t(seed);
    RandomSource player(~seed);
    bool ignored[KEY_COUNT] = {};
    check(t, true);
    uint8_t hits = 0;
    while (hits < MOLES - 1) {
      t.wait(5);
      if (t.isOver()) break;
      check(t, false);
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        if (!t.isLit(i)) ignored[i] = false;
        if (!t.isMole(i) || ignored[i] || player.below(40) > 0) continue;
        if (player.below(60) == 0) {
          ignored[i] = true;
        } else {
          t.tap(i);
          hits++;
          check(t, false);
        }
      }
    }
  }
}

void test_keys_only_light_up_after_500_ms_of_darkness() {
  uint32_t litUntil[KEY_COUNT] = {};
  bool wasLit[KEY_COUNT] = {};
  uint16_t litUp[KEY_COUNT] = {};
  uint32_t total = 0;
  // After a hit, a Mole that was not hit, and a Trap.
  enum { HIT, ESCAPED, LEFT_ALONE, ENDINGS };
  uint8_t ending[KEY_COUNT] = {};
  bool wasMole[KEY_COUNT] = {};
  uint32_t shortest[ENDINGS] = {100000, 100000, 100000};
  uint8_t mostLit = 0;
  watchManyRuns([&](const WhackToy &t, bool starts) {
    uint8_t litCount = 0;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      const bool isLit = t.isLit(i);
      if (starts) {
        litUntil[i] = t.now - 100000;
      } else if (isLit && !wasLit[i]) {
        uint32_t &rest = shortest[ending[i]];
        rest = std::min(rest, t.now - litUntil[i]);
        litUp[i]++;
        total++;
      } else if (!isLit && wasLit[i]) {
        litUntil[i] = t.now;
        ending[i] = t.key(i).b > 0 ? HIT : wasMole[i] ? ESCAPED : LEFT_ALONE;
      }
      wasLit[i] = isLit;
      wasMole[i] = t.isMole(i);
      if (isLit) litCount++;
    }
    mostLit = std::max(mostLit, litCount);
  });
  // The player only looks every 5 ms.
  for (uint32_t rest : shortest) {
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(REST_MS - 5, rest);
  }
  TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(REST_MS + 20, shortest[HIT], "too long");
  // These are rarer, but it has to count from when the Key went dark, not from
  // the Escape.
  TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(REST_MS + LATE_MS - 5,
                                       shortest[ESCAPED], "too long");
  TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(REST_MS + LATE_MS - 5,
                                       shortest[LEFT_ALONE], "too long");
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(5, mostLit, "never several");
  TEST_ASSERT_LESS_OR_EQUAL_UINT8(MAXIMUM_LIT, mostLit);
  for (uint16_t count : litUp) {
    TEST_ASSERT_UINT16_WITHIN(total / 16 / 4, total / 16, count);
  }
}

// Checks every moment of a Run that nobody plays, from its start right now up
// to the third Escape.
static uint8_t checkRunNobodyPlays(WhackToy &t) {
  static const uint8_t MOST = 16;  // more than light up in that time
  static const uint32_t NEVER = 0u - 100000;
  uint8_t moles[MOST];
  uint32_t litUpAt[MOST];
  for (uint32_t &at : litUpAt) at = NEVER;
  uint8_t count = 0;
  const auto escapesAt = [&](uint8_t i) {
    return litUpAt[i] + FIRST_LIT_MS + LATE_MS;
  };
  for (uint32_t elapsed = 0; count < 3 || elapsed < escapesAt(2); elapsed++) {
    TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(10000, elapsed, "the Run goes on");
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (!(t.key(i) == MOLE)) continue;
      // It takes a few milliseconds until a Mole visibly dims.
      if (count > 0 && moles[count - 1] == i &&
          elapsed - litUpAt[count - 1] < FIRST_LIT_MS) {
        continue;
      }
      if (count == 0) {
        TEST_ASSERT_EQUAL_UINT32(OPENING_PAUSE_MS, elapsed);
      } else {
        TEST_ASSERT_UINT32_WITHIN(
            lround(FIRST_INTERVAL_MS * INTERVAL_VARIATION) + 1,
            FIRST_INTERVAL_MS, elapsed - litUpAt[count - 1]);
      }
      TEST_ASSERT_LESS_THAN_UINT8(MOST, count);
      moles[count] = i;
      litUpAt[count] = elapsed;
      count++;
    }
    const bool glows =
        elapsed - escapesAt(0) < FIRST_GLOW_MS ||
        elapsed - escapesAt(1) < SECOND_GLOW_MS;
    Color expected[KEY_COUNT];
    for (Color &color : expected) color = glows ? GLOW : OFF;
    for (uint8_t i = 0; i < count; i++) {
      const uint32_t since = elapsed - litUpAt[i];
      if (since >= FIRST_LIT_MS) continue;
      expected[moles[i]] = dimmed(MOLE, since, FIRST_LIT_MS);
    }
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      assertSimilarColor(expected[i], t.key(i));
    }
    t.wait(1);
  }
  return moles[2];
}

void test_third_escape_ends_a_run_nobody_plays_with_a_score_of_0() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    WhackToy t(seed, 0u - 1000 * (seed % 8));  // the clock wraps in most Runs
    const uint8_t last = checkRunNobodyPlays(t);
    checkMistakeDisplay(t, last, MOLE);
    checkScoreScreen(t, 0, 32);
  }
}

void test_press_100_ms_after_a_mole_went_dark_is_too_late() {
  for (uint32_t late : {LATE_MS, LATE_MS + 60}) {
    WhackToy t(1);
    WhackToy untouched(1);
    for (WhackToy *toy : {&t, &untouched}) {
      const uint8_t first = toy->waitForNextKey();
      toy->wait(FIRST_LIT_MS + late);
      if (toy == &t) toy->tap(first);
    }
    assertSameFrame(untouched, t);
    assertColor(GLOW, t.key(otherKey(t.dimmestMole())));
  }
}

void test_hit_during_the_glow_flashes_on_its_key_only() {
  WhackToy t(1);
  t.wait(OPENING_PAUSE_MS + FIRST_LIT_MS + LATE_MS);
  const uint8_t mole = t.dimmestMole();
  t.tap(mole);
  for (uint32_t elapsed = 0; elapsed < FIRST_GLOW_MS; elapsed++) {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (i == mole) {
        checkBrightWhite(t.key(i));
      } else if (!t.isMole(i)) {
        assertColor(GLOW, t.key(i));
      }
    }
    t.wait(1);
  }
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    if (!t.isMole(i)) assertColor(OFF, t.key(i));
  }
}

void test_late_hit_prevents_the_third_escape() {
  WhackToy t(1);
  t.waitForNextKey();
  t.waitForNextKey();
  const uint8_t third = t.waitForNextKey();
  t.wait(FIRST_LIT_MS + LATE_MS - 1);
  t.tap(third);
  checkBrightWhite(t.key(third));
  t.wait(1);
  TEST_ASSERT_FALSE(t.isOver());
  letEscape(t, 1);  // the next Mole
}

void test_every_fifth_hit_is_a_point() {
  for (uint8_t hits : {1, 4, 5, 9, 10, 14, 79, 80, 84, 85, 159}) {
    WhackToy t(hits);
    playTo(t, hits);
    checkMistakeDisplay(t, letEscape(t), MOLE);
    checkScoreScreen(t, hits / 5, 32);
  }
}

void test_hitting_160_moles_plays_a_rainbow_and_shows_the_score() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    WhackToy t(seed);
    checkCelebration(t, playToTheEnd(t));
    t.wait(1);
    checkScoreScreen(t, 32, 32);
  }
}

void test_any_key_starts_a_new_run_while_waiting() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    WhackToy t(key);
    playToScore(t, 10);
    t.wait(3600000);
    t.tap(key);
    checkRunNobodyPlays(t);
  }
  WhackToy t(1);
  playToTheEnd(t);
  t.wait(CELEBRATION_MS);
  t.tap(7);
  checkRunNobodyPlays(t);
}

void test_presses_are_ignored_until_the_score_screen() {
  for (bool completed : {false, true}) {
    WhackToy t(1);
    WhackToy untouched(1);
    for (WhackToy *toy : {&t, &untouched}) {
      if (completed) {
        playToTheEnd(*toy);
      } else {
        letEscape(*toy);
      }
      toy->settle();  // so that the last Key cannot help to open the Menu
    }
    const uint32_t untilScreen =
        completed ? CELEBRATION_MS : MISTAKE_DISPLAY_MS;
    checkPressesIgnored(t, untouched, untilScreen - 2 * Toy::DEBOUNCE_MS);
    t.settle();
    checkScoreScreen(t, completed ? 32 : 0, 32);
  }
}

void test_traps_get_more_common_after_the_first_hits() {
  uint32_t traps[MOLES] = {};
  uint32_t keys[MOLES] = {};
  for (uint32_t seed = 0; seed < 200; seed++) {
    WhackToy t(seed);
    bool wasLit[KEY_COUNT] = {};
    for (uint8_t hits = 0; hits < MOLES;) {
      t.wait(10);
      TEST_ASSERT_FALSE_MESSAGE(t.isOver(), "ended by itself");
      uint8_t mole = KEY_COUNT;
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        if (t.isLit(i) && !wasLit[i]) {
          keys[hits]++;
          if (t.isTrap(i)) traps[hits]++;
          if (t.isMole(i)) mole = i;
        }
        wasLit[i] = t.isLit(i);
      }
      if (mole == KEY_COUNT) continue;
      t.tap(mole);
      hits++;
    }
  }
  for (uint8_t hits = 0; hits <= HITS_WITHOUT_TRAPS; hits++) {
    TEST_ASSERT_EQUAL_UINT32(0, traps[hits]);
  }
  // The share rises evenly, so groups of numbers of hits are compared.
  static const uint8_t GROUP = 20;
  for (uint8_t first = HITS_WITHOUT_TRAPS + 1; first < MOLES;
       first += GROUP) {
    double expected = 0;
    double variance = 0;
    uint32_t actual = 0;
    for (uint8_t hits = first; hits < first + GROUP && hits < MOLES; hits++) {
      const double share = HIGHEST_TRAP_SHARE * (hits - HITS_WITHOUT_TRAPS) /
                           (MOLES - 1 - HITS_WITHOUT_TRAPS);
      expected += keys[hits] * share;
      variance += keys[hits] * share * (1 - share);
      actual += traps[hits];
    }
    TEST_ASSERT_TRUE_MESSAGE(fabs(actual - expected) < 4 * sqrt(variance),
                             "the share of Traps");
  }
  uint32_t earlyTraps = 0;
  for (uint8_t i = 1; i <= 5; i++) earlyTraps += traps[HITS_WITHOUT_TRAPS + i];
  TEST_ASSERT_GREATER_THAN_UINT32(0, earlyTraps);
}

void test_trap_left_alone_dims_like_a_mole_and_has_no_consequences() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    WhackToy t(seed);
    const uint8_t trap = playToATrap(t, 60);
    const uint32_t litUpAt = t.now;
    assertColor(TRAP, t.key(trap));
    Color latest = TRAP;
    while (t.isTrap(trap)) {
      latest = t.key(trap);
      const uint8_t mole = t.dimmestMole();
      if (mole != KEY_COUNT) t.tap(mole);
      t.wait(1);
    }
    TEST_ASSERT_UINT8_WITHIN(2, lround(255 * DIMMEST_LEVEL), latest.r);
    TEST_ASSERT_GREATER_THAN_UINT32(LAST_LIT_MS - 1, t.now - litUpAt);
    for (uint32_t elapsed = 0; elapsed < 2 * LATE_MS; elapsed++) {
      TEST_ASSERT_TRUE(t.key(trap) == OFF);  // no glow
      const uint8_t mole = t.dimmestMole();
      if (mole != KEY_COUNT) t.tap(mole);
      t.wait(1);
    }
    letEscape(t);  // checks that it still takes three
  }
}

void test_traps_keep_dimming_while_dark_keys_glow() {
  uint32_t checked = 0;
  for (uint32_t seed = 0; seed < 50; seed++) {
    WhackToy t(seed);
    const uint8_t hits = 100;
    playTo(t, hits);
    uint32_t litUpAt[KEY_COUNT] = {};
    bool wasLit[KEY_COUNT];
    for (uint8_t i = 0; i < KEY_COUNT; i++) wasLit[i] = t.isLit(i);
    // Nothing is hit from here on, so that Moles escape while Traps are lit.
    while (!t.isOver()) {
      bool glows = false;
      for (const Color &color : t.toy.frame().keys) glows |= color == GLOW;
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        if (t.isLit(i) && !wasLit[i]) litUpAt[i] = t.now;
        wasLit[i] = t.isLit(i);
        // Those from before are not checked, as they have other lit times.
        if (!glows || !t.isTrap(i) || litUpAt[i] == 0) continue;
        assertSimilarColor(
            dimmed(TRAP, t.now - litUpAt[i], litMsAfter(hits)), t.key(i));
        checked++;
      }
      t.wait(1);
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT32(1000, checked);
}

void test_some_moles_turn_into_traps_later_in_a_run() {
  for (uint8_t hits : {HITS_WITHOUT_TURNS, uint8_t(100), uint8_t(MOLES - 1)}) {
    static const uint16_t RUNS = 300;
    uint16_t turned = 0;
    for (uint32_t seed = 0; seed < RUNS; seed++) {
      WhackToy t(seed);
      playTo(t, hits);
      const uint8_t mole = t.waitForMole();
      const uint32_t litMs = litMsAfter(hits);
      bool isTrap = false;
      for (uint32_t elapsed = 0; elapsed < litMs; elapsed++) {
        if (t.isTrap(mole) && !isTrap) {
          isTrap = true;
          turned++;
          TEST_ASSERT_TRUE(elapsed >= floor(EARLIEST_TURN * litMs));
          TEST_ASSERT_TRUE(elapsed <= ceil(LATEST_TURN * litMs));
        }
        // It keeps dimming, and does not turn back.
        assertSimilarColor(dimmed(isTrap ? TRAP : MOLE, elapsed, litMs),
                           t.key(mole));
        t.wait(1);
      }
      TEST_ASSERT_FALSE(t.isLit(mole));
    }
    const double share = HIGHEST_TURN_SHARE * (hits - HITS_WITHOUT_TURNS) /
                         (MOLES - 1 - HITS_WITHOUT_TURNS);
    TEST_ASSERT_TRUE_MESSAGE(fabs(turned - RUNS * share) <=
                                 4 * sqrt(RUNS * share * (1 - share)),
                             "the share of Moles that turn");
  }
}

// Hits every Mole as late as it can still turn, until one does right now.
// Returns its Key.
static uint8_t playToATurn(WhackToy &t) {
  uint8_t hits = 100;
  playTo(t, hits);
  uint32_t hitAt[KEY_COUNT] = {};
  bool wasMole[KEY_COUNT] = {};
  while (hits < MOLES - 1) {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (wasMole[i] && t.isTrap(i)) return i;
      if (t.isMole(i) && !wasMole[i]) {
        hitAt[i] = t.now + lround(LATEST_TURN * litMsAfter(hits)) + 2;
      }
      wasMole[i] = t.isMole(i);
      if (!wasMole[i] || t.now < hitAt[i]) continue;
      t.tap(i);
      hits++;
      wasMole[i] = false;
    }
    t.wait(1);
  }
  TEST_FAIL_MESSAGE("no Mole turns");
  return KEY_COUNT;
}

void test_mole_that_turned_can_be_hit_for_another_200_ms() {
  for (uint32_t seed = 0; seed < 10; seed++) {
    for (uint32_t late : {0u, 1u, TURN_GRACE_MS - 1}) {
      WhackToy t(seed);
      const uint8_t turned = playToATurn(t);
      if (late > 0) t.wait(late);
      TEST_ASSERT_TRUE(t.isTrap(turned));
      t.tap(turned);
      checkBrightWhite(t.key(turned));
    }
    WhackToy t(seed);
    const uint8_t turned = playToATurn(t);
    t.wait(TURN_GRACE_MS);
    t.tap(turned);
    checkMistakeDisplay(t, turned, TRAP);
  }
}

void test_pressed_trap_ends_the_run_and_blinks_red() {
  for (uint32_t seed = 0; seed < 50; seed++) {
    WhackToy t(seed);
    const uint8_t trap = playToATrap(t, HITS_WITHOUT_TRAPS + seed);
    if (seed % 2) t.waitForNextKey();  // which has to disappear
    t.tap(trap);
    checkMistakeDisplay(t, trap, TRAP);
  }
}

// On a toy where only Moles are pressed, and another where dark Keys are
// pressed all the time as well. The player waits before each hit, so that a
// Key that was pressed while it was dark has settled.
void test_pressing_dark_and_flashing_keys_has_no_effect() {
  uint16_t whileFlashing = 0;
  uint16_t afterTraps = 0;
  for (uint32_t seed = 0; seed < 15; seed++) {
    WhackToy t(seed);
    WhackToy untouched(seed);
    uint32_t litUpAt[KEY_COUNT] = {};
    uint32_t litUntil[KEY_COUNT] = {};
    bool wasTrap[KEY_COUNT] = {};
    bool wasHit[KEY_COUNT] = {};
    for (uint8_t hits = 0; hits < MOLES - 1;) {
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        if (!t.isLit(i)) {
          litUpAt[i] = t.now;
          continue;
        }
        litUntil[i] = t.now;
        wasTrap[i] = t.isTrap(i);
        wasHit[i] = false;
        if (wasTrap[i] || t.now - litUpAt[i] < 100) continue;
        t.tap(i);
        untouched.tap(i);
        wasHit[i] = true;
        hits++;
      }
      const uint8_t pressed = 1 + t.now % 14;  // never all corners
      if (!t.isLit(pressed)) {
        t.tap(pressed);
        const uint32_t since = t.now - litUntil[pressed];
        if (wasHit[pressed] && since > 2 * Toy::DEBOUNCE_MS &&
            since < HIT_FLASH_MS) {
          whileFlashing++;
        }
        if (wasTrap[pressed] && since < LATE_MS) afterTraps++;
      }
      assertSameFrame(untouched, t);
      t.wait(1);
      untouched.wait(1);
      assertSameFrame(untouched, t);
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT16(100, whileFlashing);
  TEST_ASSERT_GREATER_THAN_UINT16(100, afterTraps);
}

// One toy is updated every millisecond, and the other rarely. Random presses go
// to both, also on Moles that have just gone dark.
void test_it_does_not_matter_how_often_the_toy_is_updated() {
  uint16_t runs = 0;
  uint16_t lateHits = 0;
  for (uint32_t seed = 0; seed < 50; seed++) {
    const uint32_t startTime = 0u - 1000 * (seed % 30);
    WhackToy t(seed, startTime, 0);
    WhackToy late(seed, startTime, 0);
    if (seed % 3 == 0) {  // where a lot happens at once
      playTo(t, 120);
      playTo(late, 120);
    }
    RandomSource chance(~seed);
    const uint32_t gap = seed % 2 ? 50 : 3000;  // on average
    uint32_t moleUntil[KEY_COUNT];
    for (uint32_t &until : moleUntil) until = t.now - 1000;
    bool wasOver = false;
    for (uint32_t elapsed = 0; elapsed < 30000; elapsed++) {
      t.wait(1);
      late.now++;
      const bool isOver = t.isOver();
      if (isOver && !wasOver) runs++;
      wasOver = isOver;
      if (chance.below(gap) == 0) {
        late.wait(0);
        assertSameFrame(t, late);
      }
      for (uint8_t i = 0; i < KEY_COUNT; i++) {
        if (t.isMole(i)) moleUntil[i] = t.now;
        const bool goneDark =
            !t.isMole(i) && t.now - moleUntil[i] < LATE_MS + 20;
        const uint32_t oneIn =
            t.isMole(i) ? 500 : goneDark ? 100 : t.isTrap(i) ? 10000 : 50000;
        if (chance.below(oneIn) > 0) continue;
        t.tap(i);
        late.tap(i);
        late.wait(0);  // as it does not draw when the press was a bounce
        assertSameFrame(t, late);
        if (goneDark && t.key(i).b > 100) lateHits++;
      }
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT16(20, runs);
  TEST_ASSERT_GREATER_THAN_UINT16(20, lateHits);
}

// Opens the Menu with the corners and chooses Whack, which has to start afresh.
static void checkMenuAndNewRun(WhackToy &t) {
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(5000);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(8);
  checkRunNobodyPlays(t);
}

void test_corners_open_the_menu_at_any_time_and_whack_starts_afresh() {
  WhackToy pausing(1);
  pausing.wait(300);
  checkMenuAndNewRun(pausing);

  WhackToy playing(1);
  playTo(playing, 20);
  checkMenuAndNewRun(playing);

  WhackToy glowing(1);
  glowing.waitForNextKey();
  glowing.waitForNextKey();
  glowing.wait(FIRST_LIT_MS + LATE_MS);
  checkMenuAndNewRun(glowing);

  WhackToy mistaken(1);
  letEscape(mistaken);
  mistaken.wait(600);
  checkMenuAndNewRun(mistaken);

  WhackToy celebrating(1);
  playToTheEnd(celebrating);
  celebrating.wait(1000);
  checkMenuAndNewRun(celebrating);

  WhackToy waiting(1);
  playToScore(waiting, 3);
  checkMenuAndNewRun(waiting);
}

// Whether this Key is a corner, and all other corners are dark.
static bool isOnlyLitCorner(const WhackToy &t, uint8_t key) {
  bool isCorner = false;
  for (uint8_t corner : CORNERS) {
    if (corner == key) {
      isCorner = true;
    } else if (t.isLit(corner)) {
      return false;
    }
  }
  return isCorner;
}

// Presses this corner while the others are held, and checks that the Menu opens
// and that the Run counts with this score.
static void checkCornerEndsRun(WhackToy &t, uint8_t corner, uint8_t score) {
  for (uint8_t other : CORNERS) {
    if (other != corner) t.press(other);
  }
  t.press(corner);
  TEST_ASSERT_TRUE(t.showsMenu());
  Settings saved = {};
  TEST_ASSERT_TRUE(t.toy.takeSaveRequest(saved));
  TEST_ASSERT_EQUAL_UINT8(score, saved.bestScores[8]);
}

void test_run_counts_if_the_press_that_opens_the_menu_ends_it() {
  uint8_t trapCorners = 0;
  uint8_t moleCorners = 0;
  for (uint32_t seed = 0; seed < 100; seed++) {
    WhackToy trapped(seed, 0, 0);
    playTo(trapped, 20 * MOLES_PER_POINT);
    const uint8_t lit = trapped.waitForNextKey();
    if (trapped.isTrap(lit) && isOnlyLitCorner(trapped, lit)) {
      checkCornerEndsRun(trapped, lit, 20);
      trapCorners++;
    }

    WhackToy completing(seed, 0, 0);
    playTo(completing, MOLES - 1);
    const uint8_t last = completing.waitForMole();
    if (!isOnlyLitCorner(completing, last)) continue;
    checkCornerEndsRun(completing, last, 32);
    moleCorners++;
  }
  TEST_ASSERT_GREATER_THAN_UINT8(0, trapCorners);
  TEST_ASSERT_GREATER_THAN_UINT8(0, moleCorners);

  // The third Escape was due, but no update has shown it yet.
  WhackToy escaping(1, 0, 0);
  playTo(escaping, MOLES_PER_POINT);
  WhackToy ahead(1);
  playTo(ahead, MOLES_PER_POINT);
  letEscape(ahead);
  const uint32_t endsAt = ahead.now;
  while (escaping.now < endsAt - 1) escaping.wait(1);
  escaping.now++;
  checkCornerEndsRun(escaping, 0, 1);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_mole_lights_up_after_a_dark_pause_of_one_second);
  RUN_TEST(test_mole_dims_evenly_to_a_fifth_and_then_goes_dark);
  RUN_TEST(test_keys_light_up_faster_and_for_a_shorter_time_with_every_hit);
  RUN_TEST(test_hits_do_not_change_when_the_next_key_lights_up);
  RUN_TEST(test_key_keeps_the_time_it_was_given_when_it_lit_up);
  RUN_TEST(test_hit_mole_flashes_white_and_goes_dark);
  RUN_TEST(test_press_less_than_100_ms_after_a_mole_went_dark_is_a_hit);
  RUN_TEST(test_keys_only_light_up_after_500_ms_of_darkness);
  RUN_TEST(test_third_escape_ends_a_run_nobody_plays_with_a_score_of_0);
  RUN_TEST(test_press_100_ms_after_a_mole_went_dark_is_too_late);
  RUN_TEST(test_hit_during_the_glow_flashes_on_its_key_only);
  RUN_TEST(test_late_hit_prevents_the_third_escape);
  RUN_TEST(test_every_fifth_hit_is_a_point);
  RUN_TEST(test_hitting_160_moles_plays_a_rainbow_and_shows_the_score);
  RUN_TEST(test_any_key_starts_a_new_run_while_waiting);
  RUN_TEST(test_presses_are_ignored_until_the_score_screen);
  RUN_TEST(test_traps_get_more_common_after_the_first_hits);
  RUN_TEST(test_trap_left_alone_dims_like_a_mole_and_has_no_consequences);
  RUN_TEST(test_traps_keep_dimming_while_dark_keys_glow);
  RUN_TEST(test_some_moles_turn_into_traps_later_in_a_run);
  RUN_TEST(test_mole_that_turned_can_be_hit_for_another_200_ms);
  RUN_TEST(test_pressed_trap_ends_the_run_and_blinks_red);
  RUN_TEST(test_pressing_dark_and_flashing_keys_has_no_effect);
  RUN_TEST(test_it_does_not_matter_how_often_the_toy_is_updated);
  RUN_TEST(test_corners_open_the_menu_at_any_time_and_whack_starts_afresh);
  RUN_TEST(test_run_counts_if_the_press_that_opens_the_menu_ends_it);
  return UNITY_END();
}
