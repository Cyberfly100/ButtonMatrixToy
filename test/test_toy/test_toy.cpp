#include <Toy.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

// A stand-in Mode that shows a random shade on every Key when it starts.
class RandomShades : public Mode {
 public:
  void start(ModeContext &context) override {
    for (Color &key : context.frame.keys) {
      key.r = static_cast<uint8_t>(context.random.below(6));
    }
  }
  void update(ModeContext &) override {}
  void keyPressed(uint8_t, ModeContext &) override {}
};

static Frame startedWithSeed(uint32_t seed) {
  RandomShades shades;
  Mode *modes[] = {&shades};
  Toy toy(modes, 1, seed);
  toy.start(0);
  return toy.frame();
}

static bool sameFrame(const Frame &a, const Frame &b) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    if (a.keys[i] != b.keys[i]) return false;
  }
  return true;
}

void test_same_seed_repeats_the_same_behavior() {
  TEST_ASSERT_TRUE(sameFrame(startedWithSeed(7), startedWithSeed(7)));
}

void test_different_seeds_behave_differently() {
  TEST_ASSERT_FALSE(sameFrame(startedWithSeed(0), startedWithSeed(1)));
  TEST_ASSERT_FALSE(sameFrame(startedWithSeed(1), startedWithSeed(2)));
}

void test_random_choices_stay_in_range_and_all_occur() {
  int seen[6] = {};
  for (uint32_t seed = 0; seed < 60; seed++) {
    const Frame frame = startedWithSeed(seed);
    for (const Color &key : frame.keys) {
      TEST_ASSERT_LESS_THAN_UINT8(6, key.r);
      seen[key.r]++;
    }
  }
  // 960 choices, so about 160 each.
  for (int count : seen) TEST_ASSERT_INT_WITHIN(60, 160, count);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_same_seed_repeats_the_same_behavior);
  RUN_TEST(test_different_seeds_behave_differently);
  RUN_TEST(test_random_choices_stay_in_range_and_all_occur);
  return UNITY_END();
}
