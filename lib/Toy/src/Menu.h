#pragma once

#include <stdint.h>

#include "Frame.h"
#include "KeySet.h"

// How the Menu opens and closes, what its Keys mean and how it looks, including
// the Brightness screen that it leads to. It only says what the player has
// chosen, and remembers nothing of it. `now` is in milliseconds and wraps
// around.
class Menu {
 public:
  // How long it waits once its opening corners are released, and again after
  // each choice that leaves it open.
  static const uint32_t TIMEOUT_MS = 10000;

  // All Keys but the last are for Modes. That one is for the Brightness.
  static const uint8_t MODE_LIMIT = KEY_COUNT - 1;

  // What came of a Key event or of the time.
  struct Outcome {
    enum Kind {
      NOTHING,
      OPENED,
      CLOSED,          // without choosing a Mode
      MODE_CHOSEN,     // which closes the Menu
      SCREEN_CHANGED,  // so that it has to be drawn
      LEVEL_CHOSEN,    // of Brightness, which leaves its screen open
    };
    Kind kind;
    uint8_t number;  // of the chosen Mode or level, otherwise 0
  };

  // Closed at first. `modeCount` is from 1 to MODE_LIMIT.
  explicit Menu(uint8_t modeCount) : modeCount_(modeCount) {}

  bool isOpen() const { return state_ != State::CLOSED; }

  // Closes the Menu if its time is over. Has to come before each Key event too,
  // as the Menu may be closed by then.
  Outcome update(uint32_t now);

  // To be told of Key events also while it is closed, as the corners open it.
  // `down` are all Keys that are down after the event. A press may be left out
  // if it should not count, but no release while the Menu is open.
  Outcome keyPressed(uint8_t key, KeySet down, uint32_t now);
  Outcome keyReleased(uint8_t key, KeySet down, uint32_t now);

  // Draws over the whole frame, with the given level as the current one. Only
  // while it is open.
  void draw(Frame &frame, uint8_t currentLevel, uint32_t now) const;

 private:
  enum class State {
    CLOSED,
    AWAITING_RELEASE,  // shown, but the corners that opened it are still down
    CHOOSING,          // a Mode or the Brightness screen
    CHOOSING_LEVEL,    // on the Brightness screen, or the way back
  };

  bool takesChoices() const {
    return state_ == State::CHOOSING || state_ == State::CHOOSING_LEVEL;
  }
  // What choosing a Key leads to on the screen that is shown. Nothing if it is
  // dark.
  Outcome meaningOf(uint8_t key) const;
  Outcome choose(uint8_t key, uint32_t now);
  Outcome close();

  uint8_t modeCount_;
  State state_ = State::CLOSED;
  // Corners that choose when they are released, as they were pressed for that.
  KeySet choosingCorners_ = 0;
  uint32_t breathingSince_ = 0;  // the current level
  // When the opening corners were released or the last choice was made.
  uint32_t waitingSince_ = 0;
};
