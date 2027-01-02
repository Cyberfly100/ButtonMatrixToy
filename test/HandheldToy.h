// What several tests share: a toy in simulated hands and time, and stand-in
// Modes for tests that are not about a particular one.
#pragma once

#include <KeySet.h>
#include <Settings.h>
#include <Toy.h>
#include <unity.h>

// The corner Keys by their number in code.
static const uint8_t CORNERS[] = {0, 3, 12, 15};

// The rainbow color of each Key, taken from the owner's original program.
static const Color GRADIENT[KEY_COUNT] = {
    {0, 255, 0},   {45, 210, 0},  {93, 162, 0},  {141, 114, 0},
    {189, 66, 0},  {237, 18, 0},  {225, 0, 30},  {177, 0, 78},
    {129, 0, 126}, {81, 0, 174},  {33, 0, 222},  {0, 15, 240},
    {0, 63, 192},  {0, 111, 144}, {0, 159, 96},  {0, 207, 48},
};

inline void assertColor(Color expected, Color actual) {
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.r, actual.r, "red");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.g, actual.g, "green");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected.b, actual.b, "blue");
}

inline uint8_t otherKey(uint8_t key) { return (key + 1) % KEY_COUNT; }

// Squared straight-line distance between two Keys as they lie on the grid.
inline uint8_t distanceSquared(uint8_t a, uint8_t b) {
  const int8_t rows = a / 4 - b / 4;
  const int8_t columns = a % 4 - b % 4;
  return rows * rows + columns * columns;
}

// Nothing saved except for the Mode and the level of Brightness.
inline Settings onlySaved(uint8_t mode,
                          uint8_t brightness = Toy::NO_BRIGHTNESS) {
  Settings saved = NOTHING_SAVED;
  saved.mode = mode;
  saved.brightness = brightness;
  return saved;
}

// A Toy together with its clock and a player's hands. Whoever derives from this
// fills in the Modes and starts the Toy.
struct HandheldToy {
  Mode *modes[KEY_COUNT] = {};
  const uint8_t modeCount;
  Toy toy;
  uint32_t now;

  HandheldToy(uint8_t modeCount, uint32_t seed, uint32_t startTime)
      : modeCount(modeCount), toy(modes, modeCount, seed), now(startTime) {}

  void press(uint8_t key) { toy.keyPressed(key, now); }
  void release(uint8_t key) { toy.keyReleased(key, now); }
  // Too short to be told from a bounce, so the release only takes effect once
  // the Key has settled.
  void tap(uint8_t key) {
    press(key);
    release(key);
  }
  void wait(uint32_t duration) {
    now += duration;
    toy.update(now);
  }
  void pressCorners() {
    for (uint8_t corner : CORNERS) press(corner);
  }
  void releaseCorners() {
    for (uint8_t corner : CORNERS) release(corner);
  }
  Color key(uint8_t index) const { return toy.frame().keys[index]; }
  bool isDark() const {
    for (const Color &color : toy.frame().keys) {
      if (color != OFF) return false;
    }
    return true;
  }
  // The only Key that is lit, which this checks.
  uint8_t litKey() const {
    uint8_t found = KEY_COUNT;
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (key(i) == OFF) continue;
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(KEY_COUNT, found, "a second lit Key");
      found = i;
    }
    TEST_ASSERT_TRUE_MESSAGE(found != KEY_COUNT, "no lit Key");
    return found;
  }
  // Waits while checking that every Key stays dark.
  void waitInTheDark(uint32_t duration) {
    TEST_ASSERT_TRUE_MESSAGE(isDark(), "a lit Key");
    for (uint32_t i = 0; i < duration; i++) {
      wait(1);
      TEST_ASSERT_TRUE_MESSAGE(isDark(), "a lit Key");
    }
  }
  // Waits until a Key that was just pressed or released can change again.
  void settle() { wait(Toy::DEBOUNCE_MS); }
  // The Menu takes input from the current time on. The corners themselves still
  // have to settle before they can be pressed again.
  void openMenu() {
    settle();  // twice, in case a corner has just been tapped
    settle();
    pressCorners();
    settle();
    releaseCorners();
  }
  // The Keys for a Mode and for the Brightness in the Menu, and for a level on
  // the Brightness screen. Only these and the tests of the Menu, Brightness,
  // Sleep and bouncing Keys know the layout.
  static uint8_t menuKey(uint8_t mode) { return mode - 1; }
  static uint8_t brightnessKey() { return Toy::MODE_LIMIT; }
  static uint8_t levelKey(uint8_t level) {
    return KEY_COUNT - Toy::BRIGHTNESS_LEVELS + level - 1;
  }
  // Chooses a Mode in the open Menu or from the Brightness screen. It starts at
  // the current time.
  void choose(uint8_t mode) {
    if (!showsMenu()) returnToMenu();
    tapInMenu(menuKey(mode));
  }
  // Opens the Brightness screen from the Menu.
  void openBrightness() { tapInMenu(brightnessKey()); }
  // Chooses a level of Brightness in the open Menu or on the screen for it,
  // which stays open.
  void chooseBrightness(uint8_t level) {
    if (showsMenu()) openBrightness();
    tapInMenu(levelKey(level));
  }
  // Leads from the Brightness screen back to the Menu.
  void returnToMenu() { tapInMenu(5); }
  // Opens the Menu and chooses a Mode.
  void switchTo(uint8_t mode) {
    openMenu();
    choose(mode);
  }
  // Whether the Keys of the Modes are lit in colors and the one for the
  // Brightness in white, and no others.
  bool showsMenu() const {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (isWhite(i) != (i == brightnessKey())) return false;
      if ((key(i) != OFF) != (i < modeCount || i == brightnessKey())) {
        return false;
      }
    }
    return true;
  }
  // Whether the Keys of the levels are lit in white and all others in colors.
  bool showsBrightness() const {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      if (key(i) == OFF || isWhite(i) != (i >= levelKey(1))) return false;
    }
    return true;
  }

 private:
  bool isWhite(uint8_t index) const {
    const Color color = key(index);
    return color != OFF && color.r == color.g && color.r == color.b;
  }
  void tapInMenu(uint8_t key) {
    settle();  // in case it is a corner that has just opened the Menu
    press(key);
    if (isCorner(key)) settle();  // as it only chooses at its release
    release(key);
  }
};

inline void assertSameFrame(const Frame &expected, const HandheldToy &t) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    assertColor(expected.keys[key], t.key(key));
  }
}

// A stand-in Mode that shows its number and how often a Key was pressed since
// it started, in a color the Menu never uses.
class StandIn : public Mode {
 public:
  uint8_t number = 0;

  void start(ModeContext &context) override {
    presses_ = 0;
    draw(context);
  }
  void update(ModeContext &context) override { draw(context); }
  void keyPressed(uint8_t, ModeContext &context) override {
    presses_++;
    draw(context);
  }

 private:
  void draw(ModeContext &context) {
    for (Color &key : context.frame.keys) key = {number, presses_, 77};
  }

  uint8_t presses_ = 0;
};

// A toy with stand-in Modes, powered on at the given time.
struct StandInToy : HandheldToy {
  StandIn standIns[KEY_COUNT];

  explicit StandInToy(uint8_t modeCount, uint32_t startTime = 0,
                      uint8_t savedMode = Toy::NO_MODE,
                      uint8_t savedBrightness = Toy::NO_BRIGHTNESS)
      : HandheldToy(modeCount, 0, startTime) {
    for (uint8_t i = 0; i < KEY_COUNT; i++) {
      standIns[i].number = i + 1;
      modes[i] = &standIns[i];
    }
    toy.start(now, onlySaved(savedMode, savedBrightness));
  }
};

inline void assertPlaying(uint8_t number, uint8_t presses,
                          const StandInToy &t) {
  for (const Color &key : t.toy.frame().keys) {
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(77, key.b, "no Mode is showing");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(number, key.r, "Mode number");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(presses, key.g, "presses since start");
  }
}
