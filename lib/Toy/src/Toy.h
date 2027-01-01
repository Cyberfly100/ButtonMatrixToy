#pragma once

#include <stdint.h>

#include "Frame.h"
#include "Mode.h"
#include "RandomSource.h"

// The hardware-independent core of the toy: Key events and the current time
// go in, the colors of the Keys come out.
class Toy {
 public:
  // How long the Menu waits for a choice once its opening corners are released.
  static const uint32_t MENU_TIMEOUT_MS = 10000;

  // How long a Key's contact may bounce after it was pressed or released.
  static const uint32_t DEBOUNCE_MS = 30;

  // Stands for the absence of a Mode number, as those start at 1.
  static const uint8_t NO_MODE = 0;

  // `modes` is the ordered list of 1 to 16 Modes and must outlive the Toy. A
  // Mode's position in it determines its number. `seed` determines all
  // randomness.
  Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed);

  // Starts directly in the Mode with the saved number, or in Mode 1 if there is
  // no such Mode.
  void start(uint32_t now, uint8_t savedMode = NO_MODE);
  void keyPressed(uint8_t key, uint32_t now);
  void keyReleased(uint8_t key, uint32_t now);
  void update(uint32_t now);

  const Frame &frame() const { return frame_; }

  // The number of the Mode to save, once after a different Mode was chosen, and
  // otherwise NO_MODE.
  uint8_t takeSaveRequest();

 private:
  enum class Menu {
    CLOSED,
    AWAITING_RELEASE,  // shown, but the corners that opened it are still down
    OPEN,
  };

  // Notes what a Key event reports, and acts on it unless the Key is settling.
  void keyReported(uint8_t key, bool down, uint32_t now);
  // Ends the settling of Keys whose time is over, and acts on the changes that
  // were put off. Each counts as happening when its Key had settled, which is
  // never before anything already handled, and they are taken in that order.
  void endSettling(uint32_t now);
  void acceptChange(uint8_t key, uint32_t now);
  void handlePress(uint8_t key, uint32_t now);
  void handleRelease(uint8_t key, uint32_t now);

  // What the current Mode is given at this time.
  ModeContext contextAt(uint32_t now);
  void startCurrentMode(uint32_t now);
  void openMenu();
  // Starts the Mode of a Key chosen in the Menu, if it has one.
  void chooseMode(uint8_t key, uint32_t now);
  void closeMenuIfTimedOut(uint32_t now);

  Mode *const *modes_;
  uint8_t modeCount_;
  uint8_t currentIndex_ = 0;  // one less than the Mode number
  uint8_t saveRequest_ = NO_MODE;

  // One bit per Key. A Key settles for DEBOUNCE_MS after an accepted change.
  uint16_t reported_ = 0;  // down according to the latest event
  uint16_t down_ = 0;      // as accepted, which is all the rest of the Toy sees
  uint16_t settling_ = 0;
  uint32_t changedAt_[KEY_COUNT] = {};  // when the latest change was accepted

  Menu menu_ = Menu::CLOSED;
  uint32_t menuOpenSince_ = 0;  // when the opening corners were released
  Frame frame_ = {};
  RandomSource random_;
};
