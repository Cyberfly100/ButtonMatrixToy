#include <math.h>

#include <algorithm>
#include <initializer_list>
#include <vector>

#include "../DuelToy.h"

void setUp() {}
void tearDown() {}

void test_halves_glow_softly_until_the_players_press() {
  DuelToy t(1);
  for (uint32_t waited = 0; waited < 3600000; waited += 9999) {
    checkHalves(t, SOFT_BLUE, SOFT_YELLOW);
    t.wait(9999);
  }
}

void test_first_press_in_a_half_lights_all_of_it() {
  for (uint8_t left : LEFT_KEYS) {
    for (uint8_t right : RIGHT_KEYS) {
      DuelToy t(1);
      t.tap(left);
      checkHalves(t, BLUE, SOFT_YELLOW);
      t.wait(3600000);
      checkHalves(t, BLUE, SOFT_YELLOW);
      t.tap(right);
      checkHalves(t, BLUE, YELLOW);

      DuelToy other(1);
      other.tap(right);
      checkHalves(other, SOFT_BLUE, YELLOW);
      other.wait(100);
      other.tap(left);
      checkHalves(other, BLUE, YELLOW);
    }
  }
}

void test_pressing_again_does_not_make_the_other_player_ready() {
  DuelToy t(1);
  for (uint8_t round = 0; round < 3; round++) {
    for (uint8_t key : LEFT_KEYS) {
      t.tap(key);
      t.wait(100);
      checkHalves(t, BLUE, SOFT_YELLOW);
    }
  }
}

void test_both_halves_stay_lit_for_a_second_and_then_it_gets_dark() {
  DuelToy t(1, 0xFFFFFE00u);  // the clock wraps around after 512 ms
  t.tap(LEFT_KEY);
  t.tap(RIGHT_KEY);
  for (uint32_t elapsed = 0; elapsed < READY_MS; elapsed++) {
    checkHalves(t, BLUE, YELLOW);
    t.wait(1);
  }
  t.waitInTheDark(100);
}

void test_presses_are_ignored_once_both_are_ready() {
  DuelToy t(1);
  DuelToy untouched(1);
  for (DuelToy *toy : {&t, &untouched}) {
    toy->tap(LEFT_KEY);
    toy->tap(RIGHT_KEY);
  }
  checkPressesIgnored(t, untouched, READY_MS);
  for (uint32_t elapsed = 0; elapsed < 10000; elapsed++) {
    t.wait(1);
    untouched.wait(1);
    assertSameFrame(untouched, t);
  }
}

// The first Bout on a toy with this seed.
static SeenWait firstWait(uint32_t seed) {
  DuelToy t(seed, 0u - 100 * (seed % 100));  // the clock wraps in some
  t.getBothReady();
  return waitForSignal(t);
}

// The first Bouts on toys with many seeds. Only played once, as it takes long.
static const std::vector<SeenWait> &manyWaits() {
  static std::vector<SeenWait> waits;
  for (uint32_t seed = waits.size(); seed < 2000; seed++) {
    waits.push_back(firstWait(seed));
  }
  return waits;
}

void test_signal_comes_after_a_random_time() {
  static const uint8_t PARTS = 4;
  for (bool withFakes : {false, true}) {
    const uint32_t minimum =
        withFakes ? SHORTEST_WAIT_WITH_FAKES_MS : SHORTEST_WAIT_MS;
    const uint32_t range = LONGEST_WAIT_MS - minimum;
    uint32_t shortest = LONGEST_WAIT_MS;
    uint32_t longest = 0;
    uint32_t inPart[PARTS] = {};
    uint32_t bouts = 0;
    for (const SeenWait &seen : manyWaits()) {
      if ((seen.fakes > 0) != withFakes) continue;
      shortest = std::min(shortest, seen.duration);
      longest = std::max(longest, seen.duration);
      TEST_ASSERT_UINT32_WITHIN(range / 2, minimum + range / 2, seen.duration);
      inPart[(seen.duration - minimum) * PARTS / (range + 1)]++;
      bouts++;
    }
    TEST_ASSERT_LESS_THAN_UINT32(minimum + range / 50, shortest);
    TEST_ASSERT_GREATER_THAN_UINT32(LONGEST_WAIT_MS - range / 50, longest);
    for (uint32_t count : inPart) {
      TEST_ASSERT_UINT32_WITHIN(bouts / 20, bouts / PARTS, count);
    }
  }
}

void test_some_bouts_have_one_or_two_fakes() {
  const uint32_t total = manyWaits().size();
  uint32_t bouts[MOST_FAKES + 1] = {};
  uint32_t shown[FAKE_COLORS] = {};
  uint32_t fakes = 0;
  for (const SeenWait &seen : manyWaits()) {
    bouts[seen.fakes]++;
    for (uint8_t i = 0; i < seen.fakes; i++) {
      const Color *const found =
          std::find(FAKES, FAKES + FAKE_COLORS, seen.fake[i].color);
      TEST_ASSERT_TRUE_MESSAGE(found != FAKES + FAKE_COLORS, "the color");
      shown[found - FAKES]++;
      fakes++;
    }
  }
  for (uint8_t i = 0; i <= MOST_FAKES; i++) {
    TEST_ASSERT_UINT32_WITHIN(total / 25, lround(total * SHARES[i]), bouts[i]);
  }
  for (uint32_t count : shown) {
    TEST_ASSERT_UINT32_WITHIN(fakes / 20, fakes / FAKE_COLORS, count);
  }
}

void test_fakes_are_short_and_keep_their_distance() {
  // The most and the least darkness before the first Fake, between two, and
  // after the last one.
  uint32_t least[3] = {LONGEST_WAIT_MS, LONGEST_WAIT_MS, LONGEST_WAIT_MS};
  uint32_t most[3] = {};
  for (const SeenWait &seen : manyWaits()) {
    uint32_t darkSince = 0;
    for (uint8_t i = 0; i <= seen.fakes && seen.fakes > 0; i++) {
      const bool isLast = i == seen.fakes;
      const uint32_t darkUntil = isLast ? seen.duration : seen.fake[i].from;
      const uint8_t place = i == 0 ? 0 : isLast ? 2 : 1;
      least[place] = std::min(least[place], darkUntil - darkSince);
      most[place] = std::max(most[place], darkUntil - darkSince);
      if (isLast) break;
      TEST_ASSERT_EQUAL_UINT32(FAKE_MS, seen.fake[i].until - seen.fake[i].from);
      darkSince = seen.fake[i].until;
    }
  }
  for (uint8_t place = 0; place < 3; place++) {
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(FAKE_GAP_MS, least[place]);
    TEST_ASSERT_LESS_THAN_UINT32(FAKE_GAP_MS + 50, least[place]);
    TEST_ASSERT_GREATER_THAN_UINT32(LONGEST_WAIT_MS / 2, most[place]);
  }
}

void test_first_press_after_the_signal_gets_the_point() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    DuelToy t(key);
    t.getBothReady();
    waitForSignal(t);
    for (uint32_t elapsed = 0; elapsed < 100u * key; elapsed++) {
      TEST_ASSERT_TRUE(t.isAll(SIGNAL));
      t.wait(1);
    }
    t.tap(key);
    for (uint32_t elapsed = 0; elapsed < TIE_MS; elapsed++) {
      TEST_ASSERT_TRUE(t.isAll(SIGNAL));
      t.wait(1);
    }
    if (isLeft(key)) {
      checkResult(t, BLUE, OFF, 1, 0);
    } else {
      checkResult(t, OFF, YELLOW, 0, 1);
    }
  }
}

// A toy whose first Bout has two Fakes.
static uint32_t seedWithFakes() {
  for (uint32_t seed = 0; seed < manyWaits().size(); seed++) {
    if (manyWaits()[seed].fakes == MOST_FAKES) return seed;
  }
  TEST_FAIL_MESSAGE("no Fakes");
  return 0;
}

void test_press_before_the_signal_gives_the_other_player_the_point() {
  const uint32_t seed = seedWithFakes();
  const SeenWait seen = firstWait(seed);
  const SeenWait::Fake &fake = seen.fake[0];
  for (uint32_t pressedAt :
       {0u, 1u, 100u, fake.from - 1, fake.from, fake.from + 1, fake.until - 1,
        fake.until, seen.fake[1].from + 100, seen.fake[1].until + 100,
        seen.duration - TIE_MS, seen.duration - 1}) {
    for (uint8_t key : {LEFT_KEY, RIGHT_KEY}) {
      DuelToy t(seed);
      t.getBothReady();
      t.wait(pressedAt);
      const Color shown = t.key(0);
      t.tap(key);
      // Nothing changes until it is clear whether it is a tie.
      for (uint32_t elapsed = 0; elapsed < TIE_MS; elapsed++) {
        TEST_ASSERT_TRUE(t.isAll(shown));
        t.wait(1);
      }
      if (isLeft(key)) {
        checkResult(t, RED, YELLOW, 0, 1);
      } else {
        checkResult(t, BLUE, RED, 1, 0);
      }
    }
  }
}

void test_press_at_the_moment_of_the_signal_is_no_false_start() {
  const SeenWait seen = firstWait(3);
  DuelToy t(3);
  t.getBothReady();
  t.now += seen.duration;
  t.tap(LEFT_KEY);
  TEST_ASSERT_TRUE(t.isAll(SIGNAL));
  t.wait(TIE_MS);
  checkResult(t, BLUE, OFF, 1, 0);
}

// Both players press in the first Bout of this toy: the first one at this time
// since its start, and the other one some time later. The toy is updated every
// millisecond in between, or not at all.
static void pressBoth(DuelToy &t, uint32_t firstAt, uint8_t first, uint32_t gap,
                      uint8_t second, bool updated) {
  t.getBothReady();
  t.wait(firstAt);
  t.tap(first);
  for (uint32_t i = 0; i < gap; i++) {
    t.now++;
    if (updated) t.wait(0);
  }
  t.tap(second);
}

// Calls `check(firstAt, first, second, updated, isFalseStart)` for both orders
// of the players and for moments before, around and after the Signal.
template <typename Check>
static void forEachFirstPress(uint32_t seed, Check check) {
  const uint32_t signalAt = firstWait(seed).duration;
  for (uint32_t firstAt :
       {0u, 1000u, signalAt - 2, signalAt - 1, signalAt, signalAt + 250}) {
    for (bool leftFirst : {false, true}) {
      for (bool updated : {false, true}) {
        check(firstAt, leftFirst ? LEFT_KEY : RIGHT_KEY,
              leftFirst ? RIGHT_KEY : LEFT_KEY, updated, firstAt < signalAt);
      }
    }
  }
}

// Checks the result, and the points after it. Who pressed first gets the point,
// or the other player if it was a False Start.
static void checkFirstPressCounts(DuelToy &t, uint8_t first,
                                  bool isFalseStart) {
  if (isFalseStart) {
    checkHalves(t, isLeft(first) ? RED : BLUE, isLeft(first) ? YELLOW : RED);
  } else {
    checkHalves(t, isLeft(first) ? BLUE : OFF, isLeft(first) ? OFF : YELLOW);
  }
  t.wait(RESULT_MS);
  const bool leftWins = isLeft(first) != isFalseStart;
  checkPoints(t, leftWins, !leftWins);
}

void test_presses_of_both_players_at_practically_the_same_time_are_a_tie() {
  for (uint32_t gap = 0; gap < TIE_MS; gap++) {
    forEachFirstPress(4, [gap](uint32_t firstAt, uint8_t first, uint8_t second,
                               bool updated, bool) {
      DuelToy t(4);
      pressBoth(t, firstAt, first, gap, second, updated);
      checkResult(t, WHITE, WHITE, 0, 0);
      waitForSignal(t);  // the Bout is repeated
      t.tap(first);
      t.wait(TIE_MS);
      checkFirstPressCounts(t, first, false);
    });
  }
}

void test_only_the_first_press_counts_if_the_other_one_is_later() {
  for (uint32_t gap : {TIE_MS, TIE_MS + 1, 100u, RESULT_MS - 1}) {
    forEachFirstPress(4, [gap](uint32_t firstAt, uint8_t first, uint8_t second,
                               bool updated, bool isFalseStart) {
      DuelToy t(4);
      pressBoth(t, firstAt, first, gap, second, updated);
      checkFirstPressCounts(t, first, isFalseStart);
    });
  }
}

void test_pressing_again_does_not_change_the_result() {
  for (uint32_t gap = 0; gap <= TIE_MS + 1; gap++) {
    forEachFirstPress(4, [gap](uint32_t firstAt, uint8_t first, uint8_t,
                               bool updated, bool isFalseStart) {
      DuelToy t(4);
      const uint8_t again = first + 4;  // of the same player
      pressBoth(t, firstAt, first, gap, again, updated);
      t.wait(TIE_MS + 1 - gap);
      checkFirstPressCounts(t, first, isFalseStart);
    });
  }
}

void test_presses_are_ignored_until_the_next_bout() {
  DuelToy t(1);
  DuelToy untouched(1);
  for (DuelToy *toy : {&t, &untouched}) {
    toy->getBothReady();
    waitForSignal(*toy);
    toy->tap(LEFT_KEY);
    toy->wait(TIE_MS);
  }
  checkPressesIgnored(t, untouched, RESULT_MS + POINTS_MS);
  TEST_ASSERT_TRUE(t.isDark());
  TEST_ASSERT_EQUAL_UINT32(waitForSignal(untouched).duration,
                           waitForSignal(t).duration);
}

void test_points_fill_both_halves_from_the_outer_edges() {
  for (uint8_t left = 0; left < WINNING_POINTS; left++) {
    for (uint8_t right = 0; right < WINNING_POINTS; right++) {
      if (left + right == 0) continue;
      DuelToy t(left * WINNING_POINTS + right);
      playTo(t, left, right);
      waitForSignal(t);
      t.tap(LEFT_KEY);
      t.tap(RIGHT_KEY);  // a tie, which changes nothing
      checkResult(t, WHITE, WHITE, left, right);
    }
  }
}

static void checkNewContest(const DuelToy &t) {
  checkHalves(t, SOFT_BLUE, SOFT_YELLOW);
}

void test_without_a_press_the_players_have_to_get_ready_again() {
  DuelToy t(1, 0u - 30000);  // the clock wraps around
  playTo(t, 2, 3);
  waitForSignal(t);
  for (uint32_t elapsed = 0; elapsed < SIGNAL_MS; elapsed++) {
    TEST_ASSERT_TRUE(t.isAll(SIGNAL));
    t.wait(1);
  }
  checkPoints(t, 2, 3, SOFT_BLUE, SOFT_YELLOW);
  t.wait(3600000);
  checkPoints(t, 2, 3, SOFT_BLUE, SOFT_YELLOW);
  t.tap(RIGHT_KEY);
  checkPoints(t, 2, 3, SOFT_BLUE, YELLOW);
  t.tap(LEFT_KEY);
  checkHalves(t, BLUE, YELLOW);
  t.wait(READY_MS);
  waitForSignal(t);
  t.tap(LEFT_KEY);
  t.wait(TIE_MS);
  checkResult(t, BLUE, OFF, 3, 3);
}

void test_press_counts_until_the_signal_ends() {
  for (bool updated : {false, true}) {
    DuelToy t(1);
    t.getBothReady();
    waitForSignal(t);
    t.wait(SIGNAL_MS - 1);
    t.tap(LEFT_KEY);
    if (updated) t.wait(1);
    t.now += updated ? TIE_MS - 1 : TIE_MS;
    t.wait(0);
    checkResult(t, BLUE, OFF, 1, 0);

    // At the very end, it says that the player is ready.
    DuelToy late(1);
    late.getBothReady();
    waitForSignal(late);
    late.now += SIGNAL_MS;
    if (updated) late.wait(0);
    late.tap(LEFT_KEY);
    checkHalves(late, BLUE, SOFT_YELLOW);
  }
}

// Checks the end of a Contest from the result of the last Bout on, which has to
// have appeared right now.
static void checkEnd(DuelToy &t, uint8_t center, uint8_t left, uint8_t right) {
  t.wait(RESULT_MS);
  checkCelebration(t, center);
  t.wait(1);
  for (uint32_t waited = 0; waited < 3600000; waited += 9999) {
    checkPoints(t, left, right);
    t.wait(9999);
  }
}

void test_winning_the_last_bout_plays_a_rainbow_from_that_key() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    DuelToy t(key);
    const uint8_t left = isLeft(key) ? WINNING_POINTS - 1 : key % 5;
    const uint8_t right = isLeft(key) ? key % 5 : WINNING_POINTS - 1;
    playTo(t, left, right);
    waitForSignal(t);
    t.tap(key);
    t.wait(TIE_MS);
    checkHalves(t, isLeft(key) ? BLUE : OFF, isLeft(key) ? OFF : YELLOW);
    checkEnd(t, key, left + isLeft(key), right + !isLeft(key));
  }
}

void test_winning_by_a_false_start_plays_a_rainbow_from_the_winners_half() {
  for (uint8_t key : {LEFT_KEY, RIGHT_KEY}) {  // of who loses
    DuelToy t(1);
    playTo(t, WINNING_POINTS - 1, WINNING_POINTS - 1);
    t.tap(key);
    t.wait(TIE_MS);
    checkHalves(t, isLeft(key) ? RED : BLUE, isLeft(key) ? YELLOW : RED);
    checkEnd(t, isLeft(key) ? RIGHT_MIDDLE : LEFT_MIDDLE,
             WINNING_POINTS - isLeft(key), WINNING_POINTS - !isLeft(key));
  }
}

void test_tie_does_not_end_the_contest() {
  DuelToy t(1);
  playTo(t, WINNING_POINTS - 1, WINNING_POINTS - 1);
  waitForSignal(t);
  t.tap(LEFT_KEY);
  t.tap(RIGHT_KEY);
  checkResult(t, WHITE, WHITE, WINNING_POINTS - 1, WINNING_POINTS - 1);
}

// Until the final points stay on.
static void playToTheEnd(DuelToy &t) {
  playTo(t, WINNING_POINTS - 1, 2);
  waitForSignal(t);
  t.tap(LEFT_KEY);
  t.wait(TIE_MS + RESULT_MS + CELEBRATION_MS);
  checkPoints(t, WINNING_POINTS, 2);
}

void test_any_key_leads_to_a_new_contest() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    DuelToy t(key);
    playToTheEnd(t);
    t.tap(key);
    checkNewContest(t);  // nobody is ready yet
    t.wait(1000);
    checkNewContest(t);
    playTo(t, 1, 0);
    waitForSignal(t);
    t.tap(RIGHT_KEY);
    t.wait(TIE_MS);
    checkResult(t, OFF, YELLOW, 1, 1);
  }
}

void test_presses_are_ignored_until_the_final_points() {
  DuelToy t(1);
  DuelToy untouched(1);
  for (DuelToy *toy : {&t, &untouched}) {
    playTo(*toy, WINNING_POINTS - 1, 2);
    waitForSignal(*toy);
    toy->tap(LEFT_KEY);
    toy->wait(TIE_MS);
  }
  checkPressesIgnored(t, untouched, RESULT_MS + CELEBRATION_MS);
  checkPoints(t, WINNING_POINTS, 2);
}

void test_duel_never_asks_to_save_a_score() {
  DuelToy t(1);
  Settings saved = {};
  playToTheEnd(t);
  t.wait(10000);
  TEST_ASSERT_FALSE(t.toy.takeSaveRequest(saved));
  t.openMenu();
  t.tap(1);
  TEST_ASSERT_TRUE(t.toy.takeSaveRequest(saved));
  for (uint8_t score : saved.bestScores) TEST_ASSERT_EQUAL_UINT8(0, score);
}

// Opens the Menu and returns from it by choosing Duel, by cancelling and by
// waiting. Each has to lead to a new Contest.
static void checkMenuFrom(void (*play)(DuelToy &t)) {
  for (uint8_t way = 0; way < 3; way++) {
    DuelToy t(seedWithFakes());
    play(t);
    t.openMenu();
    TEST_ASSERT_TRUE(t.showsMenu());
    t.wait(5000);
    TEST_ASSERT_TRUE(t.showsMenu());
    if (way == 0) t.tap(9);
    if (way == 1) t.pressCorners();
    if (way == 2) t.wait(Toy::MENU_TIMEOUT_MS);
    t.wait(100);
    checkNewContest(t);
  }
}

void test_corners_open_the_menu_at_any_time_and_duel_starts_afresh() {
  checkMenuFrom([](DuelToy &) {});
  checkMenuFrom([](DuelToy &t) { t.tap(LEFT_KEY); });
  checkMenuFrom([](DuelToy &t) {
    t.tap(LEFT_KEY);
    t.tap(RIGHT_KEY);
  });
  checkMenuFrom([](DuelToy &t) { t.getBothReady(); });
  checkMenuFrom([](DuelToy &t) {
    t.getBothReady();
    while (t.isDark()) t.wait(1);  // until a Fake
  });
  checkMenuFrom([](DuelToy &t) {
    playTo(t, 1, 2);
    waitForSignal(t);
  });
  checkMenuFrom([](DuelToy &t) {
    t.getBothReady();
    waitForSignal(t);
    t.tap(LEFT_KEY);
    t.wait(TIE_MS + 100);
  });
  checkMenuFrom([](DuelToy &t) {
    t.getBothReady();
    waitForSignal(t);
    t.tap(LEFT_KEY);
    t.wait(TIE_MS + RESULT_MS + 100);
  });
  checkMenuFrom([](DuelToy &t) {
    playTo(t, WINNING_POINTS - 1, 0);
    t.tap(RIGHT_KEY);                   // a False Start
    t.wait(TIE_MS + RESULT_MS + 1000);  // during the celebration
  });
  checkMenuFrom(playToTheEnd);
}

void test_press_that_opens_the_menu_does_not_win_the_contest() {
  DuelToy t(1);
  playTo(t, 0, WINNING_POINTS - 1);
  waitForSignal(t);
  t.wait(SIGNAL_MS);  // a break, in which the other corners are pressed
  for (uint8_t corner : {0, 3, 12}) t.press(corner);
  t.wait(READY_MS);
  waitForSignal(t);
  t.press(15);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(TIE_MS);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(RESULT_MS);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.releaseCorners();
  t.wait(Toy::MENU_TIMEOUT_MS);
  checkNewContest(t);
}

// One toy is updated every millisecond, and the other rarely. Random presses go
// to both, many of them by both players at almost the same time.
void test_it_does_not_matter_how_often_the_toy_is_updated() {
  uint16_t ties = 0;
  uint16_t breaks = 0;
  uint16_t ends = 0;
  for (uint32_t seed = 0; seed < 40; seed++) {
    const uint32_t startTime = 0u - 1000 * (seed % 40);
    DuelToy t(seed, startTime);
    DuelToy late(seed, startTime);
    RandomSource chance(~seed);
    const uint32_t updateGap = seed % 2 ? 50 : 5000;  // on average
    const uint32_t pressGap = seed % 4 < 2 ? 500 : 3000;
    uint8_t other = 0;
    uint32_t otherIn = 0;  // 0 if there is no second press to come
    bool wasTie = false;
    bool wasSignal = false;
    bool wasEnd = false;
    const auto pressOnBoth = [&](uint8_t key) {
      t.tap(key);
      late.tap(key);
      late.wait(0);  // as it does not draw when the press was a bounce
      assertSameFrame(t, late);
    };
    for (uint32_t elapsed = 0; elapsed < 160000; elapsed++) {
      t.wait(1);
      late.now++;
      if (chance.below(updateGap) == 0) {
        late.wait(0);
        assertSameFrame(t, late);
      }
      if (otherIn > 0 && --otherIn == 0) pressOnBoth(other);
      if (chance.below(pressGap) == 0) {
        const uint8_t key = chance.below(KEY_COUNT);
        pressOnBoth(key);
        other = key ^ 2;  // in the other half
        const uint8_t gap = chance.below(2 * TIE_MS);
        if (gap == 0) pressOnBoth(other);
        otherIn = gap;
      }
      const bool isTie = t.isAll(WHITE);
      if (isTie && !wasTie) ties++;
      wasTie = isTie;
      if (wasSignal && t.key(13) == SOFT_BLUE) breaks++;
      wasSignal = t.isAll(SIGNAL);
      const bool isEnd =
          t.key(LEFT_POINTS[WINNING_POINTS - 1]) == BLUE && t.key(12) == OFF;
      if (isEnd && !wasEnd) ends++;
      wasEnd = isEnd;
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT16(100, ties);  // some of them are Fakes
  TEST_ASSERT_GREATER_THAN_UINT16(20, breaks);
  TEST_ASSERT_GREATER_THAN_UINT16(20, ends);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_halves_glow_softly_until_the_players_press);
  RUN_TEST(test_first_press_in_a_half_lights_all_of_it);
  RUN_TEST(test_pressing_again_does_not_make_the_other_player_ready);
  RUN_TEST(test_both_halves_stay_lit_for_a_second_and_then_it_gets_dark);
  RUN_TEST(test_presses_are_ignored_once_both_are_ready);
  RUN_TEST(test_signal_comes_after_a_random_time);
  RUN_TEST(test_some_bouts_have_one_or_two_fakes);
  RUN_TEST(test_fakes_are_short_and_keep_their_distance);
  RUN_TEST(test_first_press_after_the_signal_gets_the_point);
  RUN_TEST(test_press_before_the_signal_gives_the_other_player_the_point);
  RUN_TEST(test_press_at_the_moment_of_the_signal_is_no_false_start);
  RUN_TEST(test_presses_of_both_players_at_practically_the_same_time_are_a_tie);
  RUN_TEST(test_only_the_first_press_counts_if_the_other_one_is_later);
  RUN_TEST(test_pressing_again_does_not_change_the_result);
  RUN_TEST(test_presses_are_ignored_until_the_next_bout);
  RUN_TEST(test_points_fill_both_halves_from_the_outer_edges);
  RUN_TEST(test_without_a_press_the_players_have_to_get_ready_again);
  RUN_TEST(test_press_counts_until_the_signal_ends);
  RUN_TEST(test_winning_the_last_bout_plays_a_rainbow_from_that_key);
  RUN_TEST(test_winning_by_a_false_start_plays_a_rainbow_from_the_winners_half);
  RUN_TEST(test_tie_does_not_end_the_contest);
  RUN_TEST(test_any_key_leads_to_a_new_contest);
  RUN_TEST(test_presses_are_ignored_until_the_final_points);
  RUN_TEST(test_duel_never_asks_to_save_a_score);
  RUN_TEST(test_corners_open_the_menu_at_any_time_and_duel_starts_afresh);
  RUN_TEST(test_press_that_opens_the_menu_does_not_win_the_contest);
  RUN_TEST(test_it_does_not_matter_how_often_the_toy_is_updated);
  return UNITY_END();
}
