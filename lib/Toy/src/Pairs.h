#pragma once

#include "KeyFades.h"
#include "Mode.h"
#include "Panel.h"

// The player empties one Panel after another, with all colors visible.
class Pairs : public Mode {
 public:
  // Between every two colors of a Panel, as in ColorDistance.h.
  static constexpr float STARTING_DISTANCE = 20;
  static constexpr float MINIMUM_DISTANCE = 7;
  static const uint8_t CLOSER_PERCENT = 7;  // off it, per emptied Panel

  static const uint32_t BREATH_MS = 2000;  // of the selected Key
  // Of the color's full brightness. Bright enough to still compare the color.
  static constexpr float BREATH_MINIMUM = 1 / 3.0f;
  static const uint32_t MATCH_FADE_MS = 300;
  static const uint32_t MISMATCH_FLASH_MS = 150;
  // Outshines the colors, without drawing the current of a fully white Key.
  static const uint8_t MISMATCH_FLASH_BRIGHTNESS = 120;  // of 255

  // Between the ripple for an emptied Panel and the next one.
  static const uint32_t EMPTIED_PAUSE_MS = 500;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  static const uint8_t NO_KEY = KEY_COUNT;

  enum class Phase : uint8_t { PLAYING, RIPPLE, EMPTIED_PAUSE };

  void showNewPanel(RandomSource &random);
  // Moves on from every phase whose time is over.
  void endTimedPhases(ModeContext &context);
  // Moves on if the phase has lasted this long, and returns whether it has.
  bool moveOnAfter(uint32_t duration, Phase next, uint32_t now);
  void bringColorsCloser();
  void choose(uint8_t key, uint32_t now);
  void select(uint8_t key, uint32_t now);
  void match(uint8_t key, uint32_t now);
  void draw(ModeContext &context);
  // What a Key in play shows.
  Color shownColor(uint8_t key, uint32_t now);

  Phase phase_ = Phase::PLAYING;
  uint32_t phaseStartedAt_ = 0;  // when it was due to start; not for PLAYING

  Panel panel_;
  float distance_ = STARTING_DISTANCE;
  uint8_t emptiedBy_ = 0;  // the last Key pressed on the Panel

  uint8_t selected_ = NO_KEY;
  uint32_t selectedAt_ = 0;

  KeyFades matches_{MATCH_FADE_MS};

  // The wrong Keys of the latest Mismatches.
  bool flashing_[KEY_COUNT] = {};
  uint32_t flashedAt_[KEY_COUNT] = {};
};
