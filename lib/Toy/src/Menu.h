#pragma once

#include <stdint.h>

#include "Frame.h"
#include "KeySet.h"

// How the Menu opens and closes, what its Keys mean and how it looks. It only
// says what the player has chosen, and remembers nothing of it. `now` is in
// milliseconds and wraps around.
class Menu {
 public:
  // How long it waits once its opening corners are released, and again after
  // each choice of a Brightness.
  static const uint32_t TIMEOUT_MS = 10000;

  // The levels of Brightness, numbered from 1. The bottom row has one Key for
  // each, from left to right.
  static const uint8_t LEVELS = 4;
  // The other Keys are for Modes.
  static const uint8_t MODE_LIMIT = KEY_COUNT - LEVELS;

  // What came of a Key event or of the time.
  struct Outcome {
    enum Kind {
      NOTHING,
      OPENED,
      CLOSED,        // without a choice
      MODE_CHOSEN,   // which closes the Menu
      LEVEL_CHOSEN,  // which leaves it open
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
    CHOOSING,
  };

  // What choosing a Key leads to. Nothing if it is dark.
  Outcome meaningOf(uint8_t key) const;
  Outcome choose(uint8_t key, uint32_t now);
  Outcome close();

  uint8_t modeCount_;
  State state_ = State::CLOSED;
  // Corners that choose when they are released, as they were pressed for that.
  KeySet choosingCorners_ = 0;
  uint32_t breathingSince_ = 0;
  // When the opening corners were released or a level was last chosen.
  uint32_t waitingSince_ = 0;
};
