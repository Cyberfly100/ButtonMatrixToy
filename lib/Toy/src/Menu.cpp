#include "Menu.h"

#include "Brightness.h"
#include "Rainbow.h"
#include "Settings.h"

// The white of the Keys for the levels, of 255. The current one breathes, and
// outshines the others so that it stands out at any level.
static const uint8_t LEVEL_WHITES[Settings::BRIGHTNESS_LEVELS] = {10, 20, 35,
                                                                 60};
static const uint8_t CURRENT_LEVEL_WHITE = 120;
static const uint32_t CURRENT_LEVEL_BREATH_MS = 1500;
static const float CURRENT_LEVEL_BREATH_MINIMUM = 0.1f;

static const Menu::Outcome NOTHING = {Menu::Outcome::NOTHING, 0};

// The Key that leads to the Brightness screen. It gives as much light as each
// color of the Modes.
static const uint8_t BRIGHTNESS_KEY = Menu::MODE_LIMIT;
static const uint8_t BRIGHTNESS_KEY_WHITE = 85;
// On that screen, the top row has a Key for each level, from left to right. So
// it does not look like the Menu, and pressing BRIGHTNESS_KEY twice by accident
// only leads back.
static const uint8_t LEVEL_KEYS = Settings::BRIGHTNESS_LEVELS;

static Color white(uint8_t brightness) {
  return {brightness, brightness, brightness};
}

// The other Keys of that screen go once around the rainbow: from red below the
// first level over green and blue, which start the other rows, back towards
// red. Each gives as much light as the color of a Mode.
static Color previewColor(uint8_t key) {
  static const uint8_t RED = 85;
  const uint8_t steps =
      (key - LEVEL_KEYS) * RAINBOW_COLORS / (KEY_COUNT - LEVEL_KEYS);
  return rainbow((RED + RAINBOW_COLORS - steps) % RAINBOW_COLORS);
}

Menu::Outcome Menu::meaningOf(uint8_t key) const {
  if (state_ == State::CHOOSING_LEVEL) {
    if (key >= LEVEL_KEYS) return {Outcome::SCREEN_CHANGED, 0};
    return {Outcome::LEVEL_CHOSEN, static_cast<uint8_t>(key + 1)};
  }
  if (key == BRIGHTNESS_KEY) return {Outcome::SCREEN_CHANGED, 0};
  if (key < modeCount_) {
    return {Outcome::MODE_CHOSEN, static_cast<uint8_t>(key + 1)};
  }
  return NOTHING;
}

Menu::Outcome Menu::update(uint32_t now) {
  if (!takesChoices() || now - waitingSince_ < TIMEOUT_MS) {
    return NOTHING;
  }
  return close();
}

Menu::Outcome Menu::keyPressed(uint8_t key, KeySet down, uint32_t now) {
  const bool completesCorners =
      isCorner(key) && (down & ALL_CORNERS) == ALL_CORNERS;
  if (state_ == State::CLOSED && completesCorners) {
    state_ = State::AWAITING_RELEASE;
    choosingCorners_ = 0;
    return {Outcome::OPENED, 0};
  }
  if (!takesChoices()) return NOTHING;
  if (completesCorners) return close();
  if (!isCorner(key)) return choose(key, now);
  // It may be the start of a cancel, so it only chooses at release.
  choosingCorners_ |= keyBit(key);
  return NOTHING;
}

Menu::Outcome Menu::keyReleased(uint8_t key, KeySet down, uint32_t now) {
  if (state_ == State::AWAITING_RELEASE && !(down & ALL_CORNERS)) {
    state_ = State::CHOOSING;
    waitingSince_ = now;
  } else if (takesChoices() && choosingCorners_ & keyBit(key)) {
    choosingCorners_ &= ~keyBit(key);
    return choose(key, now);
  }
  return NOTHING;
}

Menu::Outcome Menu::choose(uint8_t key, uint32_t now) {
  const Outcome chosen = meaningOf(key);
  if (chosen.kind == Outcome::NOTHING) return chosen;
  if (chosen.kind == Outcome::MODE_CHOSEN) {
    close();
    return chosen;
  }
  if (chosen.kind == Outcome::SCREEN_CHANGED) {
    state_ = state_ == State::CHOOSING ? State::CHOOSING_LEVEL
                                       : State::CHOOSING;
    choosingCorners_ = 0;  // they were pressed for the other screen
  }
  breathingSince_ = now;  // so that the current level is bright at once
  waitingSince_ = now;
  return chosen;
}

Menu::Outcome Menu::close() {
  state_ = State::CLOSED;
  return {Outcome::CLOSED, 0};
}

void Menu::draw(Frame &frame, uint8_t currentLevel, uint32_t now) const {
  frame.clear();
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const Outcome meaning = meaningOf(key);
    if (meaning.kind == Outcome::MODE_CHOSEN) {
      // Spread over the whole rainbow, so that few Modes get very different
      // colors.
      frame.keys[key] = rainbow((meaning.number - 1) * 255 / modeCount_);
    } else if (meaning.kind == Outcome::SCREEN_CHANGED) {
      frame.keys[key] = state_ == State::CHOOSING_LEVEL
                            ? previewColor(key)
                            : white(BRIGHTNESS_KEY_WHITE);
    } else if (meaning.kind == Outcome::LEVEL_CHOSEN) {
      frame.keys[key] =
          meaning.number == currentLevel
              ? scaled(white(CURRENT_LEVEL_WHITE),
                       breath(now - breathingSince_, CURRENT_LEVEL_BREATH_MS,
                              CURRENT_LEVEL_BREATH_MINIMUM))
              : white(LEVEL_WHITES[meaning.number - 1]);
    }
  }
}
