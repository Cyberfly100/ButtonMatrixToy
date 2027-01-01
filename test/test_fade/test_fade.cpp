#include <Fade.h>
#include <Toy.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

// The toy with Fade as its only Mode, powered on at time 0.
struct FadeToy {
  Fade fade;
  Mode *modes[1] = {&fade};
  Toy toy{modes, 1, 0};

  explicit FadeToy(uint32_t now = 0) { toy.start(now); }

  Color key(uint8_t index) const { return toy.frame().keys[index]; }
};

static void assertColor(Color expected, Color actual) {
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.r, actual.r, "red");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.g, actual.g, "green");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.b, actual.b, "blue");
}

// Taken from the owner's original program.
static const Color GRADIENT[KEY_COUNT] = {
    {0, 255, 0},   {45, 210, 0},  {93, 162, 0},  {141, 114, 0},
    {189, 66, 0},  {237, 18, 0},  {225, 0, 30},  {177, 0, 78},
    {129, 0, 126}, {81, 0, 174},  {33, 0, 222},  {0, 15, 240},
    {0, 63, 192},  {0, 111, 144}, {0, 159, 96},  {0, 207, 48},
};

void test_pressed_key_lights_immediately_in_its_rainbow_color() {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    FadeToy t;
    t.toy.keyPressed(i, 100);
    assertColor(GRADIENT[i], t.key(i));
  }
}

void test_key_fades_exponentially_to_off_in_one_second() {
  FadeToy t;
  t.toy.keyPressed(0, 0);

  // The original program showed 97 after 250 ms and 32 after 500 ms.
  t.toy.update(250);
  TEST_ASSERT_UINT8_WITHIN(8, 97, t.key(0).g);
  t.toy.update(500);
  TEST_ASSERT_UINT8_WITHIN(5, 32, t.key(0).g);
  t.toy.update(1000);
  assertColor(OFF, t.key(0));
}

void test_fade_keeps_its_color_and_has_no_abrupt_cutoff() {
  FadeToy t;
  t.toy.keyPressed(3, 0);  // {141, 114, 0}
  Color previous = t.key(3);
  for (uint32_t now = 1; now <= 1000; now++) {
    t.toy.update(now);
    const Color color = t.key(3);
    TEST_ASSERT_UINT8_WITHIN(1, color.r * 114 / 141, color.g);
    TEST_ASSERT_EQUAL_UINT8(0, color.b);
    TEST_ASSERT_LESS_OR_EQUAL_UINT8(previous.r, color.r);
    TEST_ASSERT_UINT8_WITHIN(1, previous.r, color.r);
    previous = color;
  }
  assertColor(OFF, previous);
}

void test_fade_does_not_depend_on_how_often_the_toy_updates() {
  FadeToy often;
  FadeToy once;
  often.toy.keyPressed(5, 0);
  once.toy.keyPressed(5, 0);
  for (uint32_t now = 1; now <= 400; now++) often.toy.update(now);
  once.toy.update(400);
  TEST_ASSERT_TRUE(once.key(5) != OFF);
  assertColor(once.key(5), often.key(5));
}

void test_keys_fade_independently() {
  FadeToy t;
  t.toy.keyPressed(0, 0);
  t.toy.update(500);
  t.toy.keyPressed(15, 500);
  TEST_ASSERT_UINT8_WITHIN(5, 32, t.key(0).g);
  assertColor(GRADIENT[15], t.key(15));

  t.toy.update(1000);
  assertColor(OFF, t.key(0));
  TEST_ASSERT_UINT8_WITHIN(5, 26, t.key(15).g);

  t.toy.update(1500);
  assertColor(OFF, t.key(15));
}

void test_pressing_a_fading_key_restarts_it_at_full_brightness() {
  FadeToy t;
  t.toy.keyPressed(0, 0);
  t.toy.keyReleased(0, 100);
  t.toy.update(700);
  t.toy.keyPressed(0, 700);
  assertColor(GRADIENT[0], t.key(0));

  t.toy.update(1200);
  TEST_ASSERT_UINT8_WITHIN(5, 32, t.key(0).g);
  t.toy.update(1700);
  assertColor(OFF, t.key(0));
}

void test_fade_runs_on_while_the_key_is_held_or_released() {
  FadeToy t;
  t.toy.keyPressed(0, 0);
  t.toy.keyPressed(1, 0);
  t.toy.keyReleased(0, 100);
  t.toy.update(500);
  TEST_ASSERT_UINT8_WITHIN(5, 32, t.key(0).g);
  TEST_ASSERT_UINT8_WITHIN(5, 26, t.key(1).g);
}

void test_fade_survives_the_clock_wrapping_around() {
  FadeToy t(0xFFFFFF00u);
  t.toy.keyPressed(0, 0xFFFFFF00u);
  t.toy.update(0xF4);  // 500 ms later
  TEST_ASSERT_UINT8_WITHIN(5, 32, t.key(0).g);
  t.toy.update(0x2E8);  // 1000 ms later
  assertColor(OFF, t.key(0));
}

void test_toy_starts_dark_and_stays_dark_without_presses() {
  FadeToy t;
  for (uint32_t now = 0; now <= 2000; now += 10) {
    t.toy.update(now);
    for (uint8_t i = 0; i < KEY_COUNT; i++) assertColor(OFF, t.key(i));
  }
}

void test_starting_again_clears_running_fades() {
  FadeToy t;
  t.toy.keyPressed(0, 0);
  t.toy.start(100);
  assertColor(OFF, t.key(0));
  t.toy.update(200);
  assertColor(OFF, t.key(0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_pressed_key_lights_immediately_in_its_rainbow_color);
  RUN_TEST(test_key_fades_exponentially_to_off_in_one_second);
  RUN_TEST(test_fade_keeps_its_color_and_has_no_abrupt_cutoff);
  RUN_TEST(test_fade_does_not_depend_on_how_often_the_toy_updates);
  RUN_TEST(test_keys_fade_independently);
  RUN_TEST(test_pressing_a_fading_key_restarts_it_at_full_brightness);
  RUN_TEST(test_fade_runs_on_while_the_key_is_held_or_released);
  RUN_TEST(test_fade_survives_the_clock_wrapping_around);
  RUN_TEST(test_toy_starts_dark_and_stays_dark_without_presses);
  RUN_TEST(test_starting_again_clears_running_fades);
  return UNITY_END();
}
