#include <initializer_list>

#include "../MemoryToy.h"
#include "../RunChecks.h"
#include "../SimonToy.h"
#include "../SpotToy.h"
#include "../WhackToy.h"

void setUp() {}
void tearDown() {}

// How each Mode that keeps a score is played in these tests. `endRun` plays
// from the start of a Run up to the moment its score is final, which is right
// now, and returns how long it takes until the score screen is due.
struct SimonPlayer {
  typedef SimonToy ToyType;
  static const uint8_t MODE = 3;
  static const uint8_t HIGHEST = 32;
  static uint32_t endRun(SimonToy &t, uint8_t score) {
    if (score == HIGHEST) {
      playToTheEnd(t);
      return CELEBRATION_MS;
    }
    for (uint8_t length = 1; length <= score; length++) {
      t.recall(t.watch(length));
    }
    t.tap(otherKey(t.watch(score + 1)[0]));
    return MISTAKE_DISPLAY_MS;
  }
};

struct SpotPlayer {
  typedef SpotToy ToyType;
  static const uint8_t MODE = 4;
  static const uint8_t HIGHEST = 32;
  static uint32_t endRun(SpotToy &t, uint8_t score) {
    if (score == HIGHEST) {
      playToTheEnd(t);
      return CELEBRATION_MS;
    }
    t.tap(otherKey(playTo(t, score).key));
    return MISTAKE_DISPLAY_MS;
  }
};

// Only knows the first Panel of a toy with seed 1.
struct MemoryPlayer {
  typedef MemoryToy ToyType;
  static const uint8_t MODE = 6;
  static const uint8_t HIGHEST = 16;
  static uint32_t endRun(MemoryToy &t, uint8_t score) {
    const Look look = firstPanel(1);
    // The same Mismatch over and over, which is an Avoidable Mismatch except
    // for the first time.
    for (uint8_t i = 0; score < HIGHEST && i <= HIGHEST - score; i++) {
      t.tap(5);
      t.tap(wrongKey(look, 5));
      t.settle();
      t.settle();
    }
    emptyPanel(t, look);
    return RIPPLE_MS;
  }
};

struct WhackPlayer {
  typedef WhackToy ToyType;
  static const uint8_t MODE = 9;
  static const uint8_t HIGHEST = 32;
  static uint32_t endRun(WhackToy &t, uint8_t score) {
    if (score == HIGHEST) {
      playToTheEnd(t);
      return CELEBRATION_MS;
    }
    playTo(t, score * MOLES_PER_POINT);
    letEscape(t);
    return MISTAKE_DISPLAY_MS;
  }
};

// Runs a test in every Mode that keeps a score.
#define RUN_IN_EVERY_MODE(test) \
  RUN_TEST(test<SimonPlayer>);  \
  RUN_TEST(test<SpotPlayer>);   \
  RUN_TEST(test<MemoryPlayer>); \
  RUN_TEST(test<WhackPlayer>)

// Powered on with this Best Score. The clock wraps around during most Runs.
template <typename Player>
struct ScoredToy : Player::ToyType {
  explicit ScoredToy(uint8_t bestScore)
      : Player::ToyType(1, 0xFFFFF000u, bestScore) {}
};

template <typename Player>
void test_best_score_blinks_on_the_score_screen() {
  for (uint8_t best : {1, 9, 15, 16, 17, 24, 31, 32}) {
    for (uint8_t score : {0, 1, 8, 15, 16, 17, 23, 31, 32}) {
      if (score > best || best > Player::HIGHEST) continue;
      ScoredToy<Player> t(best);
      t.wait(Player::endRun(t, score));
      checkScoreScreen(t, score, best);
    }
  }
}

template <typename Player>
void test_nothing_blinks_while_the_best_score_is_0() {
  ScoredToy<Player> t(0);
  t.wait(Player::endRun(t, 0));
  checkScoreScreen(t, 0, 0);
}

// Checks the two seconds that celebrate a new Best Score, which have to have
// begun right now.
static void checkNewBestScore(HandheldToy &t, uint8_t score) {
  // From a dark grid, each point takes as long as the others to follow.
  uint8_t points = 0;
  uint16_t changedAt = 0;
  for (uint16_t elapsed = 0; elapsed < 1500; elapsed++) {
    uint8_t shown = 0;
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      const Color color = t.key(key);
      if (color != OFF) shown += color == GRADIENT[key] ? 1 : 2;
    }
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if (key + 16 < shown) {
        checkBrightWhite(t.key(key));
      } else {
        assertColor(key < shown ? GRADIENT[key] : OFF, t.key(key));
      }
    }
    if (shown != points) {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(points + 1, shown, "skips a point");
      TEST_ASSERT_UINT16_WITHIN_MESSAGE(1, 1500 / (score + 1),
                                        elapsed - changedAt, "uneven");
      points = shown;
      changedAt = elapsed;
    }
    t.wait(1);
  }
  TEST_ASSERT_EQUAL_UINT8(score, points);
  for (uint16_t elapsed = 0; elapsed < 500; elapsed++) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if (key < score) {
        checkBrightWhite(t.key(key));
      } else {
        assertColor(OFF, t.key(key));
      }
    }
    t.wait(1);
  }
}

template <typename Player>
void test_new_best_score_counts_up_before_the_score_screen() {
  for (uint8_t score : {1, 2, 9, 16, 17, 25, 32}) {
    if (score > Player::HIGHEST) continue;
    for (uint8_t before : {0, score - 1}) {
      ScoredToy<Player> t(before);
      const uint32_t untilScreen = Player::endRun(t, score);
      t.wait(untilScreen);
      checkNewBestScore(t, score);
      checkScoreScreen(t, score, score);
    }
  }
}

// What each Mode shows until then is checked in its own tests.
template <typename Player>
void test_new_best_score_changes_nothing_before_the_score_screen() {
  for (uint8_t score : {5, static_cast<int>(Player::HIGHEST)}) {
    ScoredToy<Player> t(0);
    ScoredToy<Player> usual(Player::HIGHEST);
    const uint32_t untilScreen = Player::endRun(t, score);
    Player::endRun(usual, score);
    for (uint32_t elapsed = 0; elapsed < untilScreen; elapsed++) {
      assertSameFrame(usual, t);
      t.wait(1);
      usual.wait(1);
    }
    TEST_ASSERT_TRUE(t.isDark());
  }
}

// The next Run has to look like one that began on the score screen.
template <typename Player>
void test_press_during_the_count_up_starts_a_run_and_keeps_the_best_score() {
  for (uint16_t elapsed : {0, 1, 700, 1499, 1500, 1999}) {
    ScoredToy<Player> t(2);
    ScoredToy<Player> usual(Player::HIGHEST);
    for (HandheldToy *toy : {static_cast<HandheldToy *>(&t),
                             static_cast<HandheldToy *>(&usual)}) {
      const uint32_t untilScreen =
          Player::endRun(static_cast<typename Player::ToyType &>(*toy), 7);
      toy->wait(untilScreen + elapsed);
      toy->tap(5);
    }
    for (uint16_t i = 0; i < 2500; i++) {
      assertSameFrame(usual, t);
      t.wait(1);
      usual.wait(1);
    }
  }
}

void test_later_runs_are_compared_with_the_new_best_score() {
  SpotToy t(1, 0, 0);
  t.wait(SpotPlayer::endRun(t, 3));
  t.wait(700);  // skips the rest of the count-up
  t.tap(5);
  for (uint8_t score : {2, 3}) {  // below it, and a tie
    t.wait(SpotPlayer::endRun(t, score));
    checkScoreScreen(t, score, 3);
    t.tap(5);
  }
  t.wait(SpotPlayer::endRun(t, 4));
  checkNewBestScore(t, 4);
  checkScoreScreen(t, 4, 4);
}

static void assertNoSaveRequested(HandheldToy &t) {
  Settings toSave;
  TEST_ASSERT_FALSE_MESSAGE(t.toy.takeSaveRequest(toSave), "a save request");
}

// Checks that there is exactly one request, and returns it.
static Settings takeOnlySaveRequest(HandheldToy &t) {
  Settings toSave = {};
  TEST_ASSERT_TRUE_MESSAGE(t.toy.takeSaveRequest(toSave), "no save request");
  assertNoSaveRequested(t);
  return toSave;
}

// Checks that only this Mode has a Best Score.
static void assertOnlyBestScore(uint8_t mode, uint8_t score,
                                const Settings &settings) {
  for (uint8_t i = 0; i < 12; i++) {
    TEST_ASSERT_EQUAL_UINT8(i == mode - 1 ? score : 0, settings.bestScores[i]);
  }
}

template <typename Player>
void test_new_best_score_is_saved_once_when_the_score_screen_is_due() {
  for (uint8_t score : {1, static_cast<int>(Player::HIGHEST)}) {
    ScoredToy<Player> t(score - 1);
    const uint32_t untilScreen = Player::endRun(t, score);
    for (uint32_t elapsed = 0; elapsed < untilScreen; elapsed++) {
      assertNoSaveRequested(t);
      t.wait(1);
    }
    const Settings saved = takeOnlySaveRequest(t);
    TEST_ASSERT_EQUAL_UINT8(Player::MODE, saved.mode);
    TEST_ASSERT_EQUAL_UINT8(4, saved.brightness);
    assertOnlyBestScore(Player::MODE, score, saved);
    for (uint16_t i = 0; i < 5000; i++) {
      t.wait(1);
      assertNoSaveRequested(t);
    }
    t.tap(5);
    t.wait(1000);
    t.openMenu();
    t.wait(10000);
    assertNoSaveRequested(t);
  }
}

template <typename Player>
void test_other_scores_are_not_saved() {
  for (uint8_t score : {0, 6, 7}) {
    ScoredToy<Player> t(score == 0 ? 0 : 7);
    t.wait(Player::endRun(t, score));
    t.wait(5000);
    assertNoSaveRequested(t);
    t.openMenu();
    t.wait(10000);
    assertNoSaveRequested(t);
  }
}

template <typename Player>
void test_run_counts_if_the_menu_opens_before_the_score_screen() {
  for (uint8_t score : {7, static_cast<int>(Player::HIGHEST)}) {
    ScoredToy<Player> t(5);
    Player::endRun(t, score);
    t.wait(300);
    assertNoSaveRequested(t);
    t.openMenu();
    const Settings saved = takeOnlySaveRequest(t);
    TEST_ASSERT_EQUAL_UINT8(Player::MODE, saved.mode);
    assertOnlyBestScore(Player::MODE, score, saved);
    // Choosing something else later saves it along.
    t.settle();
    t.tap(13);
    t.settle();
    t.tap(1);
    const Settings later = takeOnlySaveRequest(t);
    TEST_ASSERT_EQUAL_UINT8(2, later.mode);
    TEST_ASSERT_EQUAL_UINT8(2, later.brightness);
    assertOnlyBestScore(Player::MODE, score, later);
  }
}

// The fourth corner opens the Menu and is itself the Mistake, as the others
// were pressed while the Mode ignored it.
static void holdAllCornersBut(uint8_t corner, HandheldToy &t) {
  for (uint8_t other : CORNERS) {
    if (other != corner) t.press(other);
  }
}

static void checkMenuOpenedWithScore3(uint8_t mode, HandheldToy &t) {
  TEST_ASSERT_TRUE(t.showsMenu());
  assertOnlyBestScore(mode, 3, takeOnlySaveRequest(t));
}

void test_run_counts_if_the_press_that_opens_the_menu_ends_it() {
  uint8_t checked = 0;
  for (uint8_t corner : CORNERS) {
    SimonToy simon(1, 0, 0);
    for (uint8_t length = 1; length <= 3; length++) {
      simon.recall(simon.watch(length));
    }
    holdAllCornersBut(corner, simon);
    if (simon.watch(4)[0] != corner) {
      simon.press(corner);
      checkMenuOpenedWithScore3(3, simon);
      checked++;
    }

    SpotToy spot(1, 0, 0);
    for (uint8_t i = 0; i < 3; i++) find(spot, watch(spot));
    holdAllCornersBut(corner, spot);
    if (watch(spot).key != corner) {
      spot.press(corner);
      checkMenuOpenedWithScore3(4, spot);
      checked++;
    }
  }
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8(6, checked);
}

// In each Mode after scoring some points, at a moment when the corners do not
// make a Mistake.
static void playUnfinishedRun(SimonToy &t) {
  for (uint8_t length = 1; length <= 3; length++) t.recall(t.watch(length));
}
static void playUnfinishedRun(SpotToy &t) {
  for (uint8_t i = 0; i < 3; i++) find(t, watch(t));
}
static void playUnfinishedRun(WhackToy &t) {
  playTo(t, 3 * MOLES_PER_POINT);
}
static void playUnfinishedRun(MemoryToy &t) {
  const Look look = firstPanel(1);
  t.tap(5);
  t.tap(look.partners[5]);
}

template <typename Player>
void test_unfinished_run_does_not_count() {
  ScoredToy<Player> t(0);
  playUnfinishedRun(t);
  t.openMenu();
  assertNoSaveRequested(t);
  t.settle();
  t.tap(1);
  assertOnlyBestScore(Player::MODE, 0, takeOnlySaveRequest(t));
}

template <typename Player>
void test_press_before_an_update_has_shown_the_score_screen_still_saves() {
  ScoredToy<Player> t(0);
  const uint32_t untilScreen = Player::endRun(t, 7);
  t.wait(untilScreen - 1);
  assertNoSaveRequested(t);
  t.now++;
  t.tap(5);
  t.wait(1);
  assertOnlyBestScore(Player::MODE, 7, takeOnlySaveRequest(t));
}

void test_each_mode_has_its_own_best_score() {
  SpotToy t(1, 0, 20);
  t.wait(SpotPlayer::endRun(t, 21));
  assertOnlyBestScore(4, 21, takeOnlySaveRequest(t));
  t.openMenu();
  t.settle();
  t.tap(5);  // Memory
  assertOnlyBestScore(4, 21, takeOnlySaveRequest(t));
  playPerfectly(t, 0);
  Settings saved = takeOnlySaveRequest(t);
  TEST_ASSERT_EQUAL_UINT8(21, saved.bestScores[3]);
  TEST_ASSERT_EQUAL_UINT8(16, saved.bestScores[5]);
  checkNewBestScore(t, 16);
  checkScoreScreen(t, 16, 16);

  t.openMenu();
  t.settle();
  t.tap(3);  // a corner, so it chooses at release
  t.settle();
  saved = takeOnlySaveRequest(t);
  TEST_ASSERT_EQUAL_UINT8(21, saved.bestScores[3]);
  TEST_ASSERT_EQUAL_UINT8(16, saved.bestScores[5]);
  t.wait(SpotPlayer::endRun(t, 2));
  checkScoreScreen(t, 2, 21);
}

template <typename Player>
void test_invalid_best_score_counts_as_none() {
  for (uint8_t invalid : {Player::HIGHEST + 1, 100, 255}) {
    ScoredToy<Player> t(invalid);
    t.wait(Player::endRun(t, 0));
    checkScoreScreen(t, 0, 0);
    t.openMenu();
    t.settle();
    t.tap(1);
    assertOnlyBestScore(Player::MODE, 0, takeOnlySaveRequest(t));
  }
}

// As after going back to firmware with fewer Modes.
void test_best_scores_of_unknown_modes_are_kept() {
  StandInToy t(2);
  Settings saved = {1, 4, {}};
  saved.bestScores[5] = 12;
  saved.bestScores[11] = 32;
  t.toy.start(t.now, saved);
  t.openMenu();
  t.tap(1);
  const Settings later = takeOnlySaveRequest(t);
  TEST_ASSERT_EQUAL_UINT8(12, later.bestScores[5]);
  TEST_ASSERT_EQUAL_UINT8(32, later.bestScores[11]);
}

int main() {
  UNITY_BEGIN();
  RUN_IN_EVERY_MODE(test_best_score_blinks_on_the_score_screen);
  RUN_IN_EVERY_MODE(test_nothing_blinks_while_the_best_score_is_0);
  RUN_IN_EVERY_MODE(test_new_best_score_counts_up_before_the_score_screen);
  RUN_IN_EVERY_MODE(
      test_new_best_score_changes_nothing_before_the_score_screen);
  RUN_IN_EVERY_MODE(
      test_press_during_the_count_up_starts_a_run_and_keeps_the_best_score);
  RUN_TEST(test_later_runs_are_compared_with_the_new_best_score);
  RUN_IN_EVERY_MODE(
      test_new_best_score_is_saved_once_when_the_score_screen_is_due);
  RUN_IN_EVERY_MODE(test_other_scores_are_not_saved);
  RUN_IN_EVERY_MODE(test_run_counts_if_the_menu_opens_before_the_score_screen);
  RUN_TEST(test_run_counts_if_the_press_that_opens_the_menu_ends_it);
  RUN_IN_EVERY_MODE(test_unfinished_run_does_not_count);
  RUN_IN_EVERY_MODE(
      test_press_before_an_update_has_shown_the_score_screen_still_saves);
  RUN_TEST(test_each_mode_has_its_own_best_score);
  RUN_IN_EVERY_MODE(test_invalid_best_score_counts_as_none);
  RUN_TEST(test_best_scores_of_unknown_modes_are_kept);
  return UNITY_END();
}
