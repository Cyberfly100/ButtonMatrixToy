#pragma once

#include "KeySet.h"
#include "Mode.h"
#include "Picture.h"

// The player colors the Keys as they like. The Picture is not part of this, as
// it stays while other Modes are played.
class Paint : public Mode {
 public:
  // How long a Key is held until it goes dark.
  static const uint32_t ERASE_AFTER_MS = 500;

  // How long a single Key is held until the whole Picture goes dark, and from
  // when on it flickers as a warning. It is dimmed for the first half of each
  // flicker, so that the warning comes at once. Three of them fit in, as more
  // than that in a second can be harmful to some people.
  static const uint32_t CLEAR_AFTER_MS = 3000;
  static const uint32_t FLICKER_AFTER_MS = 2000;
  static const uint32_t FLICKER_MS = 300;
  static constexpr float FLICKER_DIM_LEVEL = 0.2f;  // of its usual colors

  // If the Picture is empty at the start, the colors light up one after another
  // on the first Keys, and go dark together.
  static const uint32_t COLOR_STEP_MS = 100;    // from one color to the next
  static const uint32_t SHOW_COLORS_MS = 1000;  // from the start until dark

  // How long after the last press the toy goes to Sleep. Longer than in other
  // Modes, so that the player can look at the Picture for a while.
  static const uint32_t SLEEP_WAIT_MS = 10 * 60 * 1000;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;
  void keyReleased(uint8_t key, ModeContext &context) override;
  void menuOpening(ModeContext &context) override;
  uint32_t sleepWait() const override { return SLEEP_WAIT_MS; }

 private:
  // Does what holding Keys has led to by now.
  void endHolding(ModeContext &context);
  void erase(uint8_t key, ModeContext &context);
  void clear(uint8_t key, ModeContext &context);
  bool isClearing() const { return clearingKey_ != NO_KEY; }
  // Of the usual colors at the moment.
  float level(uint32_t now) const;
  void draw(ModeContext &context) const;
  void drawColors(Frame &frame, uint32_t elapsed) const;

  uint8_t brush_ = Picture::DARK;  // the number of its color
  // What each Key showed before its latest press. If it was not pressed since
  // Paint started or the Picture was cleared, what it showed then.
  Picture beforePress_ = {};

  KeySet held_ = 0;  // as far as they were pressed since the start

  // Keys that go dark unless they are released in time, and of each:
  KeySet toErase_ = 0;
  uint32_t pressedAt_[KEY_COUNT] = {};
  uint32_t pressNumber_[KEY_COUNT] = {};
  // What the Brush goes back to, which is the color from before the press.
  uint8_t brushBefore_[KEY_COUNT] = {};
  uint32_t presses_ = 0;  // so far, which is the number of the latest one

  // The Key that was held alone from its press until now, and has not cleared
  // the Picture yet.
  static const uint8_t NO_KEY = KEY_COUNT;
  uint8_t clearingKey_ = NO_KEY;

  // The corner that cleared the Picture and is still held, so that the Menu may
  // still open and bring the Picture back.
  uint8_t clearedBy_ = NO_KEY;
  Picture beforeClear_ = {};      // and before the press of that corner
  KeySet paintedSinceClear_ = 0;  // without corners that are still held

  bool showsColors_ = false;  // instead of the empty Picture
  uint32_t startedAt_ = 0;
};
