// Tests the list of Modes that every toy is set up from.

#include <unity.h>

#include "../ShippedToy.h"

void setUp() {}
void tearDown() {}

void test_modes_keep_their_numbers_and_names() {
  const char *const expected[] = {"Fade", "Snake", "Simon",
                                  "Spot", "Pairs", "Memory",
                                  "Lights Out", "Ripples", "Whack",
                                  "Duel", "Flood", "Paint"};
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8(12, ModeList::COUNT);
  for (uint8_t i = 0; i < 12; i++) {
    TEST_ASSERT_EQUAL_STRING(expected[i], ModeList::name(i + 1));
  }
}

void test_toys_do_not_share_their_modes() {
  ShippedToy played(1, 0, 0);
  ShippedToy untouched(1, 0, 0);
  played.press(5);
  played.wait(1);
  untouched.wait(1);
  TEST_ASSERT_FALSE(played.isDark());
  TEST_ASSERT_TRUE(untouched.isDark());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_modes_keep_their_numbers_and_names);
  RUN_TEST(test_toys_do_not_share_their_modes);
  return UNITY_END();
}
