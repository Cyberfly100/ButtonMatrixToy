#include <initializer_list>

#include "../MemoryToy.h"
#include "../RunChecks.h"
#include "../SimonToy.h"
#include "../SpotToy.h"

void setUp() {}
void tearDown() {}

// How each Mode that keeps a score is played in these tests. `endRun` plays from
// the start of a Run up to the press that makes its score final, which is right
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

// Runs a test in every Mode that keeps a score.
#define RUN_IN_EVERY_MODE(test) \
  RUN_TEST(test<SimonPlayer>);  \
  RUN_TEST(test<SpotPlayer>);   \
  RUN_TEST(test<MemoryPlayer>)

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
  return UNITY_END();
}
