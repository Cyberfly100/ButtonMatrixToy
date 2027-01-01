#include <Fade.h>
#include <Snake.h>
#include <Toy.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

static const Color RED = {255, 0, 0};
static const Color GREEN = {0, 255, 0};
static const uint8_t CORNERS[] = {0, 3, 12, 15};

// The toy as it ships, with Snake just chosen in the Menu.
struct SnakeToy {
  Fade fade;
  Snake snake;
  Mode *modes[2] = {&fade, &snake};
  Toy toy;
  uint32_t now;

  explicit SnakeToy(uint32_t seed, uint32_t startTime = 0)
      : toy(modes, 2, seed), now(startTime) {
    toy.start(now);
    chooseSnake();
  }

  void openMenu() {
    for (uint8_t corner : CORNERS) toy.keyPressed(corner, now);
    for (uint8_t corner : CORNERS) toy.keyReleased(corner, now);
  }
  void chooseSnake() {
    openMenu();
    toy.keyPressed(1, now);
    toy.keyReleased(1, now);
  }
  void wait(uint32_t duration) {
    now += duration;
    toy.update(now);
  }
  bool isBody(uint8_t key) const { return toy.frame().keys[key] == GREEN; }

  // Checks that exactly one red and two green Keys are lit, and returns the
  // red one.
  uint8_t head() const {
    uint8_t head = KEY_COUNT;
    uint8_t heads = 0, bodies = 0, dark = 0;
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      const Color color = toy.frame().keys[key];
      if (color == RED) {
        head = key;
        heads++;
      }
      if (color == GREEN) bodies++;
      if (color == OFF) dark++;
    }
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(1, heads, "red Keys");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(2, bodies, "green Keys");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(13, dark, "dark Keys");
    return head;
  }
};

// The Keys above, right of, below and left of each Key, including over the
// edges.
static const uint8_t NEIGHBORS[KEY_COUNT][4] = {
    {12, 1, 4, 3},   {13, 2, 5, 0},    {14, 3, 6, 1},   {15, 0, 7, 2},
    {0, 5, 8, 7},    {1, 6, 9, 4},     {2, 7, 10, 5},   {3, 4, 11, 6},
    {4, 9, 12, 11},  {5, 10, 13, 8},   {6, 11, 14, 9},  {7, 8, 15, 10},
    {8, 13, 0, 15},  {9, 14, 1, 12},   {10, 15, 2, 13}, {11, 12, 3, 14},
};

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
    const uint8_t behind = NEIGHBORS[head][(i + 2) % 4];
    if (t.isBody(behind) && t.isBody(NEIGHBORS[behind][(i + 2) % 4])) return i;
  }
  TEST_FAIL_MESSAGE("the Body does not trail the Head");
  return 0;
}

void test_snake_is_chosen_in_the_menu_and_has_a_head_and_two_body_keys() {
  SnakeToy t(1);
  startingDirection(t);
}

void test_snake_starts_at_a_random_position_and_direction() {
  bool seen[KEY_COUNT][4] = {};
  for (uint32_t seed = 0; seed < 1000; seed++) {
    SnakeToy t(seed);
    const uint8_t facing = startingDirection(t);
    seen[t.head()][facing] = true;
  }
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    for (uint8_t i = 0; i < 4; i++) {
      TEST_ASSERT_TRUE_MESSAGE(seen[key][i], "a start that never happens");
    }
  }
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

void test_snake_goes_straight_on_left_or_right_equally_often_and_never_back() {
  SnakeToy t(1);
  uint8_t facing = startingDirection(t);
  uint16_t turns[4] = {};  // straight on, right, back, left
  for (uint16_t step = 0; step < 3000; step++) {
    const uint8_t before = t.head();
    t.wait(600);
    const uint8_t next = direction(before, t.head());
    turns[(next + 4 - facing) % 4]++;
    facing = next;
  }
  TEST_ASSERT_UINT16_WITHIN(150, 1000, turns[0]);
  TEST_ASSERT_UINT16_WITHIN(150, 1000, turns[1]);
  TEST_ASSERT_EQUAL_UINT16(0, turns[2]);
  TEST_ASSERT_UINT16_WITHIN(150, 1000, turns[3]);
}

void test_snake_leaves_every_edge_and_reenters_at_the_opposite_one() {
  SnakeToy t(1);
  bool moved[KEY_COUNT][4] = {};
  for (uint16_t step = 0; step < 3000; step++) {
    const uint8_t before = t.head();
    t.wait(600);
    moved[before][direction(before, t.head())] = true;
  }
  for (uint8_t i = 0; i < 4; i++) {
    TEST_ASSERT_TRUE_MESSAGE(moved[i][0], "over the top edge");
    TEST_ASSERT_TRUE_MESSAGE(moved[i * 4 + 3][1], "over the right edge");
    TEST_ASSERT_TRUE_MESSAGE(moved[12 + i][2], "over the bottom edge");
    TEST_ASSERT_TRUE_MESSAGE(moved[i * 4][3], "over the left edge");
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

void test_key_presses_do_not_affect_the_snake() {
  SnakeToy t(1);
  SnakeToy untouched(1);
  for (uint8_t step = 0; step < 50; step++) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      t.toy.keyPressed(key, t.now);
      t.toy.keyReleased(key, t.now);
    }
    TEST_ASSERT_EQUAL_UINT8(untouched.head(), t.head());
    t.wait(600);
    untouched.wait(600);
  }
}

void test_menu_opens_from_snake_and_a_new_snake_starts_afterwards() {
  SnakeToy t(1);
  t.wait(500);
  t.openMenu();
  const Frame menu = t.toy.frame();
  TEST_ASSERT_TRUE(menu.keys[0] != OFF);
  TEST_ASSERT_TRUE(menu.keys[1] != OFF);
  for (uint8_t key = 2; key < KEY_COUNT; key++) {
    TEST_ASSERT_TRUE(menu.keys[key] == OFF);
  }

  t.wait(5000);
  t.toy.keyPressed(1, t.now);
  startingDirection(t);
  const uint8_t start = t.head();
  t.wait(599);
  TEST_ASSERT_EQUAL_UINT8(start, t.head());
  t.wait(1);
  direction(start, t.head());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_snake_is_chosen_in_the_menu_and_has_a_head_and_two_body_keys);
  RUN_TEST(test_snake_starts_at_a_random_position_and_direction);
  RUN_TEST(test_snake_moves_one_key_every_600_ms);
  RUN_TEST(test_late_updates_do_not_slow_the_snake_down);
  RUN_TEST(test_body_follows_the_head_over_many_steps);
  RUN_TEST(test_snake_goes_straight_on_left_or_right_equally_often_and_never_back);
  RUN_TEST(test_snake_leaves_every_edge_and_reenters_at_the_opposite_one);
  RUN_TEST(test_path_depends_only_on_the_seed);
  RUN_TEST(test_key_presses_do_not_affect_the_snake);
  RUN_TEST(test_menu_opens_from_snake_and_a_new_snake_starts_afterwards);
  return UNITY_END();
}
