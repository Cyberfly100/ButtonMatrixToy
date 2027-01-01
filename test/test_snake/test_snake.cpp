#include <Fade.h>
#include <Snake.h>

#include <initializer_list>

#include "../HandheldToy.h"

void setUp() {}
void tearDown() {}

static const Color RED = {255, 0, 0};
static const Color GREEN = {0, 255, 0};

// The toy as it ships, powered on with Snake as the saved Mode.
struct SnakeToy : HandheldToy {
  Fade fade;
  Snake snake;

  explicit SnakeToy(uint32_t seed, uint32_t startTime = 0)
      : HandheldToy(2, seed, startTime) {
    modes[0] = &fade;
    modes[1] = &snake;
    toy.start(now, 2);
  }

  void chooseSnake() {
    openMenu();
    tap(1);
  }
  // Waits for the next step and returns how long it took.
  uint16_t measureStep() {
    const uint8_t before = fullyRedKey();
    for (uint16_t waited = 1; waited <= 1000; waited++) {
      wait(1);
      if (fullyRedKey() != before) return waited;
    }
    TEST_FAIL_MESSAGE("the Snake does not move");
    return 0;
  }
  // Catches the Snake, and waits for the next one.
  void catchSnake() {
    tap(fullyRedKey());
    wait(1000);
  }
  // Presses a Key that is not part of the Snake, and a different one each time,
  // so that Misses can follow each other at once.
  void miss() {
    Color color;
    do {
      missedKey_ = (missedKey_ + 1) % KEY_COUNT;
      color = toy.frame().keys[missedKey_];
    } while (color == RED || color == GREEN);
    tap(missedKey_);
  }

  bool isBody(uint8_t key) const { return toy.frame().keys[key] == GREEN; }

  // How many Keys show each of the colors that matter in Snake.
  struct ColorCounts {
    uint8_t red, green, dark, dimWhite, dimRed;
  };
  ColorCounts countColors() const {
    ColorCounts counts = {};
    for (const Color &color : toy.frame().keys) {
      const bool dim = color.r > 0 && color.r < 128;
      if (color == RED) counts.red++;
      if (color == GREEN) counts.green++;
      if (color == OFF) counts.dark++;
      if (dim && color.g == color.r && color.b == color.r) counts.dimWhite++;
      if (dim && color.g == 0 && color.b == 0) counts.dimRed++;
    }
    return counts;
  }

  // Whether nothing but a Snake is lit; the ripple looks different.
  bool showsSnake() const {
    const ColorCounts counts = countColors();
    return counts.red == 1 && counts.green == 2 && counts.dark == 13;
  }
  // Whether a Snake is shown with every other Key dim white.
  bool flashesWhite() const {
    const ColorCounts counts = countColors();
    return counts.red == 1 && counts.green == 2 && counts.dimWhite == 13;
  }
  // Whether the whole grid is red, with the Head the brightest.
  bool flashesRed() const {
    const ColorCounts counts = countColors();
    return counts.red == 1 && counts.dimRed == 15;
  }
  // Whether the Keys of the two Modes are lit, and no others.
  bool showsMenu() const {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if ((toy.frame().keys[key] != OFF) != (key < 2)) return false;
    }
    return true;
  }

  // The Head, also while a flash lights the Keys around it. Checks that exactly
  // one Key is fully red.
  uint8_t fullyRedKey() const {
    uint8_t found = KEY_COUNT;
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if (toy.frame().keys[key] != RED) continue;
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, found, "a second Head");
      found = key;
    }
    TEST_ASSERT_TRUE_MESSAGE(found != KEY_COUNT, "no Head");
    return found;
  }
  // The Head, while nothing but the Snake is lit, which this checks.
  uint8_t head() const {
    const ColorCounts counts = countColors();
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(1, counts.red, "red Keys");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(2, counts.green, "green Keys");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(13, counts.dark, "dark Keys");
    return fullyRedKey();
  }

 private:
  uint8_t missedKey_ = 0;
};

static const uint8_t NONE = KEY_COUNT;

// The Keys above, right of, below and left of each Key. There are none beyond
// the edges.
static const uint8_t NEIGHBORS[KEY_COUNT][4] = {
    {NONE, 1, 4, NONE}, {NONE, 2, 5, 0},    {NONE, 3, 6, 1},
    {NONE, NONE, 7, 2}, {0, 5, 8, NONE},    {1, 6, 9, 4},
    {2, 7, 10, 5},      {3, NONE, 11, 6},   {4, 9, 12, NONE},
    {5, 10, 13, 8},     {6, 11, 14, 9},     {7, NONE, 15, 10},
    {8, 13, NONE, NONE}, {9, 14, NONE, 12}, {10, 15, NONE, 13},
    {11, NONE, NONE, 14},
};

// The Key two away from another one in a direction.
static uint8_t twoAway(uint8_t key, uint8_t direction) {
  const uint8_t next = NEIGHBORS[key][direction];
  return next == NONE ? NONE : NEIGHBORS[next][direction];
}

// The direction from one Key to a neighbor, as an index into NEIGHBORS.
static uint8_t direction(uint8_t from, uint8_t to) {
  for (uint8_t i = 0; i < 4; i++) {
    if (NEIGHBORS[from][i] == to) return i;
  }
  TEST_FAIL_MESSAGE("the Keys are not next to each other");
  return 0;
}

// Checks that a Snake that has just started has its Body in a straight line
// behind the Head, and returns the direction it faces.
static uint8_t startingDirection(const SnakeToy &t) {
  const uint8_t head = t.head();
  for (uint8_t i = 0; i < 4; i++) {
    const uint8_t end = twoAway(head, (i + 2) % 4);
    if (end == NONE) continue;
    if (t.isBody(NEIGHBORS[head][(i + 2) % 4]) && t.isBody(end)) return i;
  }
  TEST_FAIL_MESSAGE("the Body does not trail the Head");
  return 0;
}

void test_snake_is_chosen_in_the_menu_and_has_a_head_and_two_body_keys() {
  SnakeToy t(1);
  t.toy.start(t.now, 1);  // in Fade
  TEST_ASSERT_FALSE(t.showsSnake());
  t.chooseSnake();
  startingDirection(t);
}

// Checks for every Key and direction that a Snake has started there, if there is
// room for its Body.
static void checkAllStartsSeen(const bool (&seen)[KEY_COUNT][4]) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    for (uint8_t i = 0; i < 4; i++) {
      const bool fits = twoAway(key, (i + 2) % 4) != NONE;
      TEST_ASSERT_EQUAL_MESSAGE(fits, seen[key][i], "starts here");
    }
  }
}

void test_snake_starts_at_a_random_position_and_direction() {
  bool seen[KEY_COUNT][4] = {};
  for (uint32_t seed = 0; seed < 1000; seed++) {
    SnakeToy t(seed);
    const uint8_t facing = startingDirection(t);
    seen[t.head()][facing] = true;
  }
  checkAllStartsSeen(seen);
}

void test_snake_moves_one_key_every_600_ms() {
  SnakeToy t(1, 0xFFFFFC00u);  // the clock wraps around after 1024 ms
  for (uint8_t step = 0; step < 5; step++) {
    const uint8_t before = t.head();
    t.wait(599);
    TEST_ASSERT_EQUAL_UINT8(before, t.head());
    t.wait(1);
    direction(before, t.head());  // fails unless it is a neighbor
  }
}

void test_late_updates_do_not_slow_the_snake_down() {
  SnakeToy t(1);
  SnakeToy late(1);
  t.wait(600);
  late.wait(650);
  TEST_ASSERT_EQUAL_UINT8(t.head(), late.head());
  t.wait(600);
  late.wait(550);
  TEST_ASSERT_EQUAL_UINT8(t.head(), late.head());
}

void test_body_follows_the_head_over_many_steps() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    SnakeToy t(seed);
    uint8_t previous = t.head();
    uint8_t beforePrevious = NEIGHBORS[previous][(startingDirection(t) + 2) % 4];
    for (uint16_t step = 0; step < 1000; step++) {
      t.wait(600);
      const uint8_t head = t.head();  // three Keys lit, so no self-collision
      direction(previous, head);
      TEST_ASSERT_TRUE_MESSAGE(t.isBody(previous), "Key behind the Head");
      TEST_ASSERT_TRUE_MESSAGE(t.isBody(beforePrevious), "end of the Body");
      beforePrevious = previous;
      previous = head;
    }
  }
}

void test_snake_picks_equally_among_the_ways_open_to_it_and_never_goes_back() {
  SnakeToy t(1);
  uint8_t facing = startingDirection(t);
  // How often each turn (straight on, right, back, left) was taken, by whether
  // the edge was straight ahead, to the right or to the left. In a corner only
  // one way is open.
  uint16_t turns[8][4] = {};
  for (uint16_t step = 0; step < 20000; step++) {
    const uint8_t before = t.head();
    uint8_t edges = 0;
    if (NEIGHBORS[before][facing] == NONE) edges |= 1;
    if (NEIGHBORS[before][(facing + 1) % 4] == NONE) edges |= 2;
    if (NEIGHBORS[before][(facing + 3) % 4] == NONE) edges |= 4;
    t.wait(600);
    const uint8_t next = direction(before, t.head());  // fails over an edge
    turns[edges][(next + 4 - facing) % 4]++;
    facing = next;
  }
  for (uint8_t edges = 0; edges < 7; edges++) {
    if (edges == 6) continue;  // edges on both sides do not occur
    const bool open[4] = {!(edges & 1), !(edges & 2), false, !(edges & 4)};
    const uint8_t ways = open[0] + open[1] + open[3];
    uint16_t total = 0;
    for (uint16_t count : turns[edges]) total += count;
    TEST_ASSERT_GREATER_THAN_UINT16_MESSAGE(500, total, "too few to judge");
    for (uint8_t turn = 0; turn < 4; turn++) {
      const uint16_t expected = open[turn] ? total / ways : 0;
      const uint16_t tolerance = ways > 1 && open[turn] ? total / 12 : 0;
      TEST_ASSERT_UINT16_WITHIN(tolerance, expected, turns[edges][turn]);
    }
  }
}

void test_snake_reaches_every_key_without_crossing_the_edges() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    SnakeToy t(seed);
    bool visited[KEY_COUNT] = {};
    for (uint16_t step = 0; step < 1000; step++) {
      const uint8_t before = t.head();
      visited[before] = true;
      t.wait(600);
      direction(before, t.head());  // fails unless it is a neighbor
    }
    for (bool key : visited) TEST_ASSERT_TRUE(key);
  }
}

void test_path_depends_only_on_the_seed() {
  SnakeToy a(1);
  SnakeToy same(1);
  SnakeToy other(2);
  uint8_t differences = 0;
  for (uint8_t step = 0; step < 100; step++) {
    TEST_ASSERT_EQUAL_UINT8(a.head(), same.head());
    if (a.head() != other.head()) differences++;
    a.wait(600);
    same.wait(600);
    other.wait(600);
  }
  TEST_ASSERT_GREATER_THAN_UINT8(50, differences);
}

// Squared straight-line distance between two Keys as they lie on the grid.
static uint8_t distanceSquared(uint8_t a, uint8_t b) {
  const int8_t rows = a / 4 - b / 4;
  const int8_t columns = a % 4 - b % 4;
  return rows * rows + columns * columns;
}

void test_catch_plays_a_rainbow_ripple_spreading_from_the_head() {
  bool caught[KEY_COUNT] = {};
  for (uint32_t seed = 0; seed < 200; seed++) {
    SnakeToy t(seed, 0xFFFFFE00u);  // the clock wraps during the ripple
    const uint8_t head = t.head();
    caught[head] = true;
    t.tap(head);
    uint16_t litAt[KEY_COUNT];
    bool lit[KEY_COUNT] = {};
    bool reddish = false, greenish = false, bluish = false;
    for (uint16_t elapsed = 0; elapsed < 1000; elapsed++) {
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        const Color color = t.toy.frame().keys[key];
        if (color == OFF) continue;
        if (!lit[key]) litAt[key] = elapsed;
        lit[key] = true;
        if (color.r > 150) reddish = true;
        if (color.g > 150) greenish = true;
        if (color.b > 150) bluish = true;
      }
      if (elapsed < 999) t.wait(1);
    }
    TEST_ASSERT_TRUE(reddish && greenish && bluish);
    TEST_ASSERT_TRUE(lit[head]);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(0, litAt[head], "the Head lights first");
    for (uint8_t a = 0; a < KEY_COUNT; a++) {
      TEST_ASSERT_TRUE_MESSAGE(lit[a], "the ripple reaches every Key");
      for (uint8_t b = 0; b < KEY_COUNT; b++) {
        if (distanceSquared(head, a) < distanceSquared(head, b)) {
          TEST_ASSERT_LESS_THAN_UINT16(litAt[b], litAt[a]);
        }
      }
    }
  }
  for (bool key : caught) TEST_ASSERT_TRUE(key);
}

void test_new_snake_starts_at_a_random_place_after_the_ripple() {
  bool seen[KEY_COUNT][4] = {};
  for (uint32_t seed = 0; seed < 1000; seed++) {
    SnakeToy t(seed);
    t.tap(t.head());
    t.wait(999);
    TEST_ASSERT_FALSE(t.showsSnake());
    t.wait(1);
    const uint8_t facing = startingDirection(t);
    seen[t.head()][facing] = true;
  }
  checkAllStartsSeen(seen);
}

void test_each_catch_shortens_the_step_by_15_percent_down_to_100_ms() {
  // 600 ms times 0.85 for each Catch, rounded down.
  const uint16_t expected[] = {600, 510, 433, 368, 313, 266, 226, 192,
                               163, 138, 118, 100, 100, 100, 100};
  SnakeToy t(1);
  for (uint16_t stepTime : expected) {
    TEST_ASSERT_UINT16_WITHIN(1, stepTime, t.measureStep());
    const uint16_t second = t.measureStep();
    TEST_ASSERT_UINT16_WITHIN(1, stepTime, second);
    if (stepTime == 100) TEST_ASSERT_EQUAL_UINT16(100, second);
    t.catchSnake();
  }
}

void test_starting_snake_again_restores_the_starting_speed() {
  SnakeToy t(1);
  t.catchSnake();
  t.chooseSnake();
  TEST_ASSERT_EQUAL_UINT16(600, t.measureStep());
}

void test_key_the_head_left_less_than_100_ms_ago_still_counts() {
  for (uint16_t late : {0, 1, 99}) {
    SnakeToy t(1);
    const uint8_t left = t.head();
    t.wait(600);
    if (late > 0) t.wait(late);
    t.tap(left);
    TEST_ASSERT_FALSE(t.showsSnake());
    TEST_ASSERT_TRUE_MESSAGE(t.toy.frame().keys[left] != OFF,
                             "the ripple starts at the pressed Key");
  }
  for (uint16_t late : {100, 101, 500}) {
    SnakeToy t(1);
    const uint8_t left = t.head();
    t.wait(600);
    t.wait(late);
    const uint8_t head = t.head();
    t.tap(left);
    TEST_ASSERT_TRUE(t.flashesWhite());
    TEST_ASSERT_EQUAL_UINT8(head, t.fullyRedKey());
  }
}

void test_grace_period_runs_from_when_the_move_was_shown() {
  SnakeToy t(1);
  const uint8_t left = t.head();
  t.wait(650);  // the step was due 50 ms earlier
  t.wait(99);
  t.tap(left);
  TEST_ASSERT_FALSE(t.showsSnake());
}

void test_head_still_shown_when_its_step_is_due_can_be_caught() {
  SnakeToy t(1);
  const uint8_t shown = t.head();
  t.wait(599);
  t.now += 20;  // no update in between
  t.tap(shown);
  TEST_ASSERT_FALSE(t.showsSnake());
}

void test_grace_period_at_the_fastest_speed_covers_only_the_latest_key() {
  for (uint8_t stepsAgo = 1; stepsAgo <= 2; stepsAgo++) {
    SnakeToy t(1);
    for (uint8_t i = 0; i < 12; i++) {
      t.catchSnake();
    }
    const uint8_t left = t.head();
    for (uint8_t i = 0; i < stepsAgo; i++) t.wait(100);
    t.tap(left);
    TEST_ASSERT_EQUAL(stepsAgo == 2, t.flashesWhite());
  }
}

void test_other_keys_are_not_caught() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    SnakeToy t(1);  // no step yet, so the Head has not left any Key
    const uint8_t head = t.head();
    if (key == head) continue;
    t.tap(key);
    TEST_ASSERT_TRUE(t.flashesWhite());
    TEST_ASSERT_EQUAL_UINT8(head, t.fullyRedKey());
    TEST_ASSERT_EQUAL_UINT16(600, t.measureStep());
  }
}

void test_new_snake_has_not_just_left_a_key() {
  for (uint32_t seed = 0; seed < 100; seed++) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      SnakeToy t(seed);
      t.wait(600);
      t.catchSnake();
      const uint8_t head = t.head();
      if (key == head) continue;
      t.tap(key);
      TEST_ASSERT_TRUE(t.flashesWhite());
      TEST_ASSERT_EQUAL_UINT8(head, t.fullyRedKey());
    }
  }
}

void test_presses_during_the_ripple_are_ignored() {
  SnakeToy t(1);
  SnakeToy untouched(1);
  t.tap(t.head());
  untouched.tap(untouched.head());
  for (uint16_t elapsed = 0; elapsed < 1000; elapsed += 50) {
    // One row after another, as all corners together would open the Menu.
    const uint8_t row = elapsed / 50 % 4;
    for (uint8_t i = 0; i < 4; i++) t.tap(row * 4 + i);
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      TEST_ASSERT_TRUE(t.toy.frame().keys[key] ==
                       untouched.toy.frame().keys[key]);
    }
    t.wait(50);
    untouched.wait(50);
  }
  TEST_ASSERT_EQUAL_UINT8(untouched.head(), t.head());
  TEST_ASSERT_UINT16_WITHIN(1, 510, t.measureStep());
}

void test_corners_open_the_menu_during_the_ripple() {
  SnakeToy t(1);
  t.tap(t.head());
  t.wait(300);
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(2000);
  TEST_ASSERT_TRUE(t.showsMenu());

  t.tap(1);
  startingDirection(t);
  TEST_ASSERT_EQUAL_UINT16(600, t.measureStep());
}

void test_menu_opens_from_snake_and_a_new_snake_starts_afterwards() {
  SnakeToy t(1);
  t.wait(500);
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());

  t.wait(5000);
  t.press(1);
  startingDirection(t);
  const uint8_t start = t.head();
  t.wait(599);
  TEST_ASSERT_EQUAL_UINT8(start, t.head());
  t.wait(1);
  direction(start, t.head());
}

void test_miss_shows_a_brief_dim_white_flash_around_the_snake() {
  SnakeToy t(1, 0xFFFFFF80u);  // the clock wraps during the flash
  const uint8_t head = t.head();
  t.miss();
  TEST_ASSERT_TRUE(t.flashesWhite());
  t.wait(Snake::MISS_FLASH_MS - 1);
  TEST_ASSERT_TRUE(t.flashesWhite());
  t.wait(1);
  TEST_ASSERT_TRUE(t.showsSnake());
  TEST_ASSERT_EQUAL_UINT8(head, t.head());
}

void test_press_on_either_body_key_is_a_miss() {
  for (uint8_t which = 0; which < 2; which++) {
    SnakeToy t(1);
    t.wait(1200);  // one step, as one update takes at most one
    t.wait(0);     // and the other
    t.wait(100);   // out of the grace period
    uint8_t body[2], count = 0;
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if (t.isBody(key)) body[count++] = key;
    }
    t.tap(body[which]);
    TEST_ASSERT_TRUE(t.flashesWhite());
  }
}

void test_snake_keeps_moving_during_a_flash_and_can_be_caught() {
  SnakeToy t(1);
  const uint8_t before = t.head();
  t.wait(599);
  t.miss();
  t.wait(1);
  TEST_ASSERT_TRUE(t.flashesWhite());
  direction(before, t.fullyRedKey());  // fails unless it is a neighbor
  t.settle();  // twice, in case the Head is now on the Key of the Miss
  t.settle();
  TEST_ASSERT_TRUE(t.flashesWhite());
  t.tap(t.fullyRedKey());
  TEST_ASSERT_FALSE(t.flashesWhite());
  // Nothing of the flash is left in the ripple, which starts at one Key.
  uint8_t lit = 0;
  for (const Color &color : t.toy.frame().keys) lit += color != OFF;
  TEST_ASSERT_EQUAL_UINT8(1, lit);
  t.wait(1000);
  TEST_ASSERT_TRUE(t.showsSnake());
}

void test_third_miss_flashes_the_whole_grid_red() {
  SnakeToy t(1, 0xFFFFFF00u);  // the clock wraps during the flash
  const uint8_t head = t.head();
  t.miss();
  t.miss();
  TEST_ASSERT_TRUE(t.flashesWhite());
  t.miss();
  TEST_ASSERT_TRUE(t.flashesRed());
  TEST_ASSERT_EQUAL_UINT8(head, t.fullyRedKey());
  t.wait(Snake::RESET_FLASH_MS - 1);
  TEST_ASSERT_TRUE(t.flashesRed());
  t.wait(1);
  TEST_ASSERT_TRUE(t.showsSnake());
}

void test_third_miss_restores_the_starting_speed_without_a_jump() {
  SnakeToy t(1);
  for (uint8_t i = 0; i < 4; i++) t.catchSnake();
  TEST_ASSERT_UINT16_WITHIN(1, 313, t.measureStep());
  t.miss();
  TEST_ASSERT_UINT16_WITHIN(1, 313, t.measureStep());
  t.miss();
  TEST_ASSERT_UINT16_WITHIN(1, 313, t.measureStep());
  const uint8_t head = t.fullyRedKey();
  t.wait(200);
  t.miss();
  TEST_ASSERT_TRUE(t.flashesRed());
  // The step in progress is lengthened too: 600 ms since the latest one.
  TEST_ASSERT_EQUAL_UINT16(400, t.measureStep());
  direction(head, t.fullyRedKey());  // fails unless it is a neighbor
  TEST_ASSERT_EQUAL_UINT16(600, t.measureStep());
}

void test_speed_reset_clears_the_count() {
  SnakeToy t(1);
  for (uint8_t round = 0; round < 3; round++) {
    t.miss();
    TEST_ASSERT_TRUE(t.flashesWhite());
    t.miss();
    TEST_ASSERT_TRUE(t.flashesWhite());
    t.miss();
    TEST_ASSERT_TRUE(t.flashesRed());
    t.wait(Snake::RESET_FLASH_MS);
  }
}

void test_snake_can_be_caught_during_the_red_flash() {
  SnakeToy t(1);
  for (uint8_t i = 0; i < 3; i++) t.miss();
  t.tap(t.fullyRedKey());
  TEST_ASSERT_FALSE(t.flashesRed());
  t.wait(1000);
  TEST_ASSERT_TRUE(t.showsSnake());
  TEST_ASSERT_EQUAL_UINT16(510, t.measureStep());
}

void test_miss_during_the_red_flash_counts_but_does_not_cut_it_short() {
  SnakeToy t(1);
  for (uint8_t i = 0; i < 3; i++) t.miss();
  t.wait(Snake::RESET_FLASH_MS - 1);
  t.miss();
  TEST_ASSERT_TRUE(t.flashesRed());
  t.wait(1);
  TEST_ASSERT_TRUE(t.showsSnake());
  t.miss();
  TEST_ASSERT_TRUE(t.flashesWhite());
  t.miss();
  TEST_ASSERT_TRUE(t.flashesRed());
}

void test_a_bouncing_press_is_one_miss() {
  SnakeToy t(1);
  const uint8_t key = (t.head() + 10) % KEY_COUNT;  // out of the Snake's reach
  TEST_ASSERT_FALSE(t.isBody(key));
  for (uint8_t misses = 1; misses <= 3; misses++) {
    for (uint8_t bounce = 0; bounce < 4; bounce++) {
      t.press(key);
      t.wait(3);
      t.release(key);
      t.wait(3);
    }
    t.press(key);
    TEST_ASSERT_EQUAL(misses == 3, t.flashesRed());
    TEST_ASSERT_EQUAL(misses < 3, t.flashesWhite());
    t.wait(70);
    t.release(key);
    t.wait(80);
  }
}

// Checks that it takes three more Misses to reset the speed.
static void checkNoMissesCounted(SnakeToy &t) {
  t.miss();
  t.miss();
  TEST_ASSERT_TRUE(t.flashesWhite());
  t.miss();
  TEST_ASSERT_TRUE(t.flashesRed());
}

void test_catch_clears_the_misses() {
  SnakeToy t(1);
  t.miss();
  t.miss();
  t.catchSnake();
  checkNoMissesCounted(t);
}

void test_presses_during_the_ripple_are_not_misses() {
  SnakeToy t(1);
  t.tap(t.head());
  t.wait(500);
  t.tap(5);
  t.tap(6);
  t.wait(500);
  checkNoMissesCounted(t);
}

void test_starting_snake_again_clears_the_misses_and_the_flash() {
  SnakeToy t(1);
  t.miss();
  t.miss();
  t.chooseSnake();
  TEST_ASSERT_TRUE(t.showsSnake());
  t.wait(100);  // the Keys used to choose have to settle
  checkNoMissesCounted(t);
  t.chooseSnake();
  TEST_ASSERT_TRUE(t.showsSnake());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_snake_is_chosen_in_the_menu_and_has_a_head_and_two_body_keys);
  RUN_TEST(test_snake_starts_at_a_random_position_and_direction);
  RUN_TEST(test_snake_moves_one_key_every_600_ms);
  RUN_TEST(test_late_updates_do_not_slow_the_snake_down);
  RUN_TEST(test_body_follows_the_head_over_many_steps);
  RUN_TEST(test_snake_picks_equally_among_the_ways_open_to_it_and_never_goes_back);
  RUN_TEST(test_snake_reaches_every_key_without_crossing_the_edges);
  RUN_TEST(test_path_depends_only_on_the_seed);
  RUN_TEST(test_catch_plays_a_rainbow_ripple_spreading_from_the_head);
  RUN_TEST(test_new_snake_starts_at_a_random_place_after_the_ripple);
  RUN_TEST(test_each_catch_shortens_the_step_by_15_percent_down_to_100_ms);
  RUN_TEST(test_starting_snake_again_restores_the_starting_speed);
  RUN_TEST(test_key_the_head_left_less_than_100_ms_ago_still_counts);
  RUN_TEST(test_grace_period_runs_from_when_the_move_was_shown);
  RUN_TEST(test_head_still_shown_when_its_step_is_due_can_be_caught);
  RUN_TEST(test_grace_period_at_the_fastest_speed_covers_only_the_latest_key);
  RUN_TEST(test_other_keys_are_not_caught);
  RUN_TEST(test_new_snake_has_not_just_left_a_key);
  RUN_TEST(test_presses_during_the_ripple_are_ignored);
  RUN_TEST(test_corners_open_the_menu_during_the_ripple);
  RUN_TEST(test_menu_opens_from_snake_and_a_new_snake_starts_afterwards);
  RUN_TEST(test_miss_shows_a_brief_dim_white_flash_around_the_snake);
  RUN_TEST(test_press_on_either_body_key_is_a_miss);
  RUN_TEST(test_snake_keeps_moving_during_a_flash_and_can_be_caught);
  RUN_TEST(test_third_miss_flashes_the_whole_grid_red);
  RUN_TEST(test_third_miss_restores_the_starting_speed_without_a_jump);
  RUN_TEST(test_speed_reset_clears_the_count);
  RUN_TEST(test_snake_can_be_caught_during_the_red_flash);
  RUN_TEST(test_miss_during_the_red_flash_counts_but_does_not_cut_it_short);
  RUN_TEST(test_a_bouncing_press_is_one_miss);
  RUN_TEST(test_catch_clears_the_misses);
  RUN_TEST(test_presses_during_the_ripple_are_not_misses);
  RUN_TEST(test_starting_snake_again_clears_the_misses_and_the_flash);
  return UNITY_END();
}
