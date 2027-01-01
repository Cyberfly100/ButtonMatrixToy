#include <math.h>

#include <algorithm>

#include "../HandheldToy.h"
#include "../PerceivedColor.h"
#include "../RainbowRippleCheck.h"
#include "../RunChecks.h"
#include "../ShippedToy.h"

void setUp() {}
void tearDown() {}

static const uint32_t CROSSING_MS = 1000;  // from corner to opposite corner
static const double CROSSING = sqrt(18);   // the same in Keys
static const double TAIL_MS = 1.5 / CROSSING * CROSSING_MS;
// When the longest Wave, which is one from a corner, is over.
static const uint32_t LONGEST_MS = 1354;

// Powered on with Ripples as the saved Mode.
struct RipplesToy : ShippedToy {
  explicit RipplesToy(uint32_t seed, uint32_t startTime = 0)
      : ShippedToy(8, seed, startTime) {}
};

static double distanceBetween(uint8_t a, uint8_t b) {
  return sqrt(distanceSquared(a, b));
}

void test_grid_is_dark_until_a_key_is_pressed() {
  RipplesToy t(1, 0xFFFFFE00u);  // the clock wraps around after 512 ms
  t.waitInTheDark(3000);
}

void test_pressed_key_is_fully_lit_at_once_and_alone() {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    RipplesToy t(key);
    t.press(key);
    TEST_ASSERT_EQUAL_UINT8(key, t.litKey());
    rainbowPosition(t.key(key));  // which checks that it is at full strength
  }
}

void test_wave_spreads_at_constant_speed_and_gets_weaker() {
  for (uint8_t center = 0; center < KEY_COUNT; center++) {
    RipplesToy t(center, 0xFFFFFE00u);  // the clock wraps under way
    t.press(center);
    const Color color = t.key(center);
    uint16_t litAt[KEY_COUNT] = {};
    double previous[KEY_COUNT] = {};
    previous[center] = 1;
    for (uint32_t elapsed = 1; elapsed <= LONGEST_MS; elapsed++) {
      t.wait(1);
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        const double distance = distanceBetween(center, key);
        const double arrival = distance / CROSSING * CROSSING_MS;
        const double level = brightness(color, t.key(key));
        if (elapsed < arrival - 1) {
          TEST_ASSERT_TRUE_MESSAGE(level == 0, "too early");
        } else if (key != center && litAt[key] == 0 && level > 0) {
          litAt[key] = elapsed;
          TEST_ASSERT_TRUE_MESSAGE(elapsed < arrival + 2, "too late");
          // From full strength down to 30% at the opposite corner.
          const double strength = 1 - 0.7 * distance / CROSSING;
          TEST_ASSERT_TRUE_MESSAGE(fabs(level - strength) < 0.02, "strength");
        } else {
          TEST_ASSERT_TRUE_MESSAGE(level <= previous[key], "gets brighter");
          TEST_ASSERT_TRUE_MESSAGE(previous[key] - level < 0.02, "abrupt");
        }
        // The dim end of the tail is too weak to be shown.
        if (elapsed > arrival + 2 && elapsed < arrival + 0.8 * TAIL_MS) {
          TEST_ASSERT_TRUE_MESSAGE(level > 0, "too narrow");
        }
        if (elapsed > arrival + TAIL_MS) {
          TEST_ASSERT_TRUE_MESSAGE(level == 0, "too wide");
        }
        previous[key] = level;
      }
    }
    checkSpreading(litAt, center);
    t.waitInTheDark(1000);
  }
}

void test_holding_and_releasing_a_key_change_nothing() {
  RipplesToy held(1);
  RipplesToy released(1);
  held.press(5);
  released.press(5);
  for (uint16_t elapsed = 0; elapsed < 3000; elapsed++) {
    if (elapsed == 300) released.release(5);
    held.wait(1);
    released.wait(1);
    assertSameFrame(held, released);
  }
  held.release(5);
  held.waitInTheDark(1000);
}

void test_each_wave_has_a_clearly_different_color_from_the_one_before() {
  bool seenFirst[RAINBOW_LENGTH] = {};
  bool seenLater[RAINBOW_LENGTH] = {};
  for (uint32_t seed = 0; seed < 1000; seed++) {
    RipplesToy t(seed);
    Color previous = OFF;
    for (uint8_t i = 0; i < 5; i++) {
      t.tap(seed % KEY_COUNT);
      const Color color = t.key(seed % KEY_COUNT);
      (i == 0 ? seenFirst : seenLater)[rainbowPosition(color)] = true;
      if (i > 0) {
        TEST_ASSERT_TRUE_MESSAGE(
            perceivedDistance(previous, color) > 25 - 0.001, "too similar");
      }
      previous = color;
      t.wait(LONGEST_MS);
    }
  }
  // A few may not come up by chance.
  for (const bool *seen : {seenFirst, seenLater}) {
    TEST_ASSERT_GREATER_THAN(240,
                             std::count(seen, seen + RAINBOW_LENGTH, true));
  }
}

struct Press {
  uint8_t key;
  uint32_t at;  // in milliseconds
};

// What a Key shows, or would show if its lights had no limit.
struct Light {
  double channels[3];

  double strongest() const {
    return std::max(channels[0], std::max(channels[1], channels[2]));
  }
  double total() const { return channels[0] + channels[1] + channels[2]; }
};

static const double BRIGHTEST_GRID = 5760;

static double totalLight(const HandheldToy &t) {
  double total = 0;
  for (const Color &key : t.toy.frame().keys) total += key.r + key.g + key.b;
  return total;
}

// Plays several presses and compares what shows with the light of the same
// Waves on their own, each sent when the one before was over.
struct Mixture {
  uint32_t fullKeys = 0;   // how often a Key was too bright for its lights
  uint32_t fullGrids = 0;  // how often the whole grid was too bright
  uint32_t meetings = 0;   // how often Waves met on a Key

  template <size_t COUNT>
  void check(uint32_t seed, const Press (&presses)[COUNT]) {
    static Frame alone[COUNT][LONGEST_MS];
    RipplesToy single(seed);
    for (size_t i = 0; i < COUNT; i++) {
      single.tap(presses[i].key);
      for (Frame &frame : alone[i]) {
        frame = single.toy.frame();
        single.wait(1);
      }
    }

    RipplesToy t(seed, 0xFFFFFF00u);  // the clock wraps after 256 ms
    size_t sent = 0;
    for (uint32_t now = 0; now < presses[COUNT - 1].at + LONGEST_MS; now++) {
      for (; sent < COUNT && presses[sent].at == now; sent++) {
        t.tap(presses[sent].key);
      }
      Light sum[KEY_COUNT] = {};
      for (size_t i = 0; i < sent; i++) {
        const uint32_t elapsed = now - presses[i].at;
        if (elapsed < LONGEST_MS) add(alone[i][elapsed], sum);
      }
      compare(sum, COUNT, t);
      t.wait(1);
    }
    TEST_ASSERT_TRUE(t.isDark());
  }

 private:
  void add(const Frame &frame, Light (&sum)[KEY_COUNT]) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      const Color &color = frame.keys[key];
      if (color != OFF && sum[key].total() > 0) meetings++;
      const double channels[3] = {1.0 * color.r, 1.0 * color.g, 1.0 * color.b};
      for (uint8_t i = 0; i < 3; i++) sum[key].channels[i] += channels[i];
    }
  }

  // The tolerance is for the light of each Wave on its own having been rounded
  // to whole numbers.
  void compare(Light (&sum)[KEY_COUNT], double tolerance, const RipplesToy &t) {
    double total = 0;
    for (Light &light : sum) {
      const double strongest = light.strongest();
      if (strongest > 255) {
        fullKeys++;
        for (double &channel : light.channels) channel *= 255 / strongest;
      }
      total += light.total();
    }
    const double level = fmin(1, BRIGHTEST_GRID / fmax(total, 1));
    TEST_ASSERT_TRUE_MESSAGE(totalLight(t) <= BRIGHTEST_GRID, "too bright");
    if (level < 1) {
      fullGrids++;
      // All but what rounding takes off each channel.
      TEST_ASSERT_TRUE_MESSAGE(
          totalLight(t) >= BRIGHTEST_GRID - 3 * KEY_COUNT, "too dark");
    }
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      const Color color = t.key(key);
      const double shown[3] = {1.0 * color.r, 1.0 * color.g, 1.0 * color.b};
      for (uint8_t i = 0; i < 3; i++) {
        const double expected = sum[key].channels[i] * level;
        TEST_ASSERT_TRUE_MESSAGE(
            fabs(expected - shown[i]) <= tolerance, "mixture");
      }
    }
  }
};

void test_waves_add_up_where_they_meet() {
  Mixture mixture;
  for (uint32_t seed = 0; seed < 50; seed++) {
    mixture.check(seed, {{0, 0}, {15, 0}});
    mixture.check(seed, {{4, 0}, {6, 250}});
  }
  TEST_ASSERT_GREATER_THAN_UINT32(1000, mixture.meetings);
}

void test_same_key_sends_a_second_wave_while_the_first_is_under_way() {
  Mixture mixture;
  for (uint32_t seed = 0; seed < 50; seed++) {
    mixture.check(seed, {{5, 0}, {5, 100}});
    mixture.check(seed, {{5, 0}, {5, 700}});
  }
  TEST_ASSERT_GREATER_THAN_UINT32(1000, mixture.meetings);
}

void test_very_bright_key_keeps_its_mixed_color() {
  Mixture mixture;
  for (uint32_t seed = 0; seed < 50; seed++) {
    mixture.check(seed, {{5, 0}, {5, 60}, {5, 120}, {5, 180}});
  }
  TEST_ASSERT_GREATER_THAN_UINT32(1000, mixture.fullKeys);
}

void test_very_bright_grid_dims_evenly() {
  // All Keys within 30 ms. Three corners come first and are up again when the
  // last one goes down, as all four at once would open the Menu.
  Mixture mixture;
  for (uint32_t seed = 0; seed < 50; seed++) {
    mixture.check(seed, {{0, 0},   {3, 0},   {12, 0},  {1, 30},
                         {2, 30},  {4, 30},  {5, 30},  {6, 30},
                         {7, 30},  {8, 30},  {9, 30},  {10, 30},
                         {11, 30}, {13, 30}, {14, 30}, {15, 30}});
  }
  TEST_ASSERT_GREATER_THAN_UINT32(1000, mixture.fullGrids);
}

void test_seventeenth_wave_replaces_the_oldest() {
  for (uint32_t seed = 0; seed < 20; seed++) {
    RipplesToy t(seed);
    RipplesToy without(seed);  // the first Wave is over before the others
    for (RipplesToy *toy : {&t, &without}) toy->tap(0);
    t.settle();
    without.wait(LONGEST_MS);
    bool differed = false;
    for (uint8_t i = 0; i < 16; i++) {
      for (RipplesToy *toy : {&t, &without}) toy->tap(1 + i % 15);
      if (i < 15) {
        for (uint8_t key = 0; key < KEY_COUNT; key++) {
          differed |= t.key(key) != without.key(key);
        }
        for (RipplesToy *toy : {&t, &without}) toy->settle();
      }
    }
    TEST_ASSERT_TRUE(differed);
    for (uint32_t elapsed = 0; elapsed < LONGEST_MS; elapsed++) {
      assertSameFrame(without, t);
      for (RipplesToy *toy : {&t, &without}) toy->wait(1);
    }
  }
}

void test_finished_waves_do_not_count_towards_the_limit() {
  RipplesToy t(1);
  t.tap(0);
  // 15 Waves from the middle, which are over before the one from the corner.
  static const uint8_t MIDDLE[] = {5, 6, 9, 10};
  for (uint8_t i = 0; i < 15; i++) {
    t.tap(MIDDLE[i % 4]);
    t.wait(15);
  }
  t.wait(1275 - 15 * 15);
  const Color last = t.key(15);
  TEST_ASSERT_TRUE(last != OFF);
  t.tap(0);
  assertColor(last, t.key(15));
}

void test_late_updates_do_not_change_what_shows() {
  RipplesToy often(1);
  RipplesToy rarely(1);
  for (RipplesToy *toy : {&often, &rarely}) {
    toy->tap(0);
    toy->wait(200);
    toy->tap(10);
  }
  for (uint16_t i = 0; i < 400; i++) often.wait(1);
  rarely.wait(400);
  TEST_ASSERT_FALSE(often.isDark());
  assertSameFrame(often, rarely);
}

static void sendSomeWaves(RipplesToy &t) {
  for (uint8_t key : {5, 10, 1}) {
    t.tap(key);
    t.wait(50);
  }
}

// Checks that nothing is left from before, and that a press acts as usual.
static void checkFreshStart(RipplesToy &t) {
  t.waitInTheDark(LONGEST_MS);
  t.tap(5);
  TEST_ASSERT_EQUAL_UINT8(5, t.litKey());
  rainbowPosition(t.key(5));  // which checks that it is at full strength
}

void test_corners_open_the_menu_while_waves_move_and_ripples_starts_afresh() {
  RipplesToy t(1);
  sendSomeWaves(t);
  t.openMenu();
  TEST_ASSERT_TRUE(t.showsMenu());
  t.wait(50);
  TEST_ASSERT_TRUE(t.showsMenu());
  t.tap(7);
  checkFreshStart(t);
}

void test_ripples_starts_afresh_after_the_menu_closes_without_a_choice() {
  RipplesToy cancelled(1);
  sendSomeWaves(cancelled);
  cancelled.openMenu();
  cancelled.settle();
  cancelled.pressCorners();
  checkFreshStart(cancelled);

  RipplesToy timedOut(1);
  sendSomeWaves(timedOut);
  timedOut.openMenu();
  timedOut.wait(Toy::MENU_TIMEOUT_MS);
  checkFreshStart(timedOut);
}

void test_first_wave_after_a_start_can_have_any_color() {
  uint8_t similar = 0;
  for (uint32_t seed = 0; seed < 200; seed++) {
    RipplesToy t(seed);
    t.openMenu();  // whose last corner sends the last Wave before
    RipplesToy same(seed);
    for (uint8_t corner : {0, 3, 12}) {
      same.tap(corner);
      same.wait(LONGEST_MS);
    }
    same.tap(15);
    const Color last = same.key(15);
    t.tap(7);
    t.tap(5);
    if (perceivedDistance(last, t.key(5)) < 25) similar++;
  }
  TEST_ASSERT_GREATER_THAN_UINT8(20, similar);
}

void test_ripples_can_be_chosen_from_another_mode() {
  RipplesToy t(1);
  t.openMenu();
  t.tap(1);
  t.wait(1000);
  t.openMenu();
  t.tap(7);
  checkFreshStart(t);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_grid_is_dark_until_a_key_is_pressed);
  RUN_TEST(test_pressed_key_is_fully_lit_at_once_and_alone);
  RUN_TEST(test_wave_spreads_at_constant_speed_and_gets_weaker);
  RUN_TEST(test_holding_and_releasing_a_key_change_nothing);
  RUN_TEST(test_each_wave_has_a_clearly_different_color_from_the_one_before);
  RUN_TEST(test_waves_add_up_where_they_meet);
  RUN_TEST(test_same_key_sends_a_second_wave_while_the_first_is_under_way);
  RUN_TEST(test_very_bright_key_keeps_its_mixed_color);
  RUN_TEST(test_very_bright_grid_dims_evenly);
  RUN_TEST(test_seventeenth_wave_replaces_the_oldest);
  RUN_TEST(test_finished_waves_do_not_count_towards_the_limit);
  RUN_TEST(test_late_updates_do_not_change_what_shows);
  RUN_TEST(
      test_corners_open_the_menu_while_waves_move_and_ripples_starts_afresh);
  RUN_TEST(test_ripples_starts_afresh_after_the_menu_closes_without_a_choice);
  RUN_TEST(test_first_wave_after_a_start_can_have_any_color);
  RUN_TEST(test_ripples_can_be_chosen_from_another_mode);
  return UNITY_END();
}
