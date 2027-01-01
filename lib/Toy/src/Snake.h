#pragma once

#include "Mode.h"

// A Snake wanders the grid by itself, one Key at a time, and the player tries to
// catch its Head.
class Snake : public Mode {
 public:
  static const uint8_t LENGTH = 3;  // the Head and the Body, 2 or 3 Keys
  static const uint32_t STARTING_STEP_MS = 600;
  static const uint32_t MINIMUM_STEP_MS = 100;
  static const uint32_t SPEED_UP_PERCENT = 15;  // off the step, per Catch
  // How long the Key the Head has left can still be pressed for a Catch.
  static const uint32_t GRACE_MS = 100;
  static const uint32_t RIPPLE_MS = 1000;
  static const uint8_t MISS_LIMIT = 3;  // Misses that reset the speed
  static const uint32_t MISS_FLASH_MS = 150;
  static const uint8_t MISS_FLASH_BRIGHTNESS = 40;  // of 255
  static const uint32_t RESET_FLASH_MS = 400;
  // Dimmer than the Head, so that it can still be found.
  static const uint8_t RESET_FLASH_BRIGHTNESS = 60;  // of 255

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  static const uint8_t NO_KEY = KEY_COUNT;

  void place(ModeContext &context);
  bool layOut(uint8_t head, uint8_t direction);
  void step(RandomSource &random);
  bool isCatch(uint8_t key, uint32_t now) const;
  bool occupies(uint8_t key) const;
  void draw(Frame &frame) const;
  void miss(ModeContext &context);
  bool endFlashIfOver(uint32_t now);
  void catchAt(uint8_t key, ModeContext &context);
  void speedUp();
  void drawRipple(ModeContext &context) const;

  uint8_t keys_[LENGTH] = {};  // from the Head to the end of the Body
  uint32_t stepMs_ = STARTING_STEP_MS;
  uint32_t steppedAt_ = 0;  // when the latest step was due

  // The Key the Head moved away from in the latest step, if this Snake has
  // taken one, and when the player saw it do so.
  uint8_t leftKey_ = NO_KEY;
  uint32_t leftAt_ = 0;

  uint8_t misses_ = 0;  // since the last Catch or speed reset

  // MISS lights the Keys around the Snake, RESET all but the Head.
  enum class Flash : uint8_t { NONE, MISS, RESET };
  Flash flash_ = Flash::NONE;
  uint32_t flashedAt_ = 0;

  bool rippling_ = false;  // instead of showing the Snake
  uint8_t caughtKey_ = 0;
  uint32_t caughtAt_ = 0;
};
