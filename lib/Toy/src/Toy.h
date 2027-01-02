#pragma once

#include <stdint.h>

#include "Frame.h"
#include "KeySet.h"
#include "Menu.h"
#include "Mode.h"
#include "RandomSource.h"
#include "Settings.h"
#include "SettingsKeeper.h"
#include "Sleep.h"

// The hardware-independent core of the toy: Key events and the current time
// go in, the colors of the Keys and the Brightness come out.
class Toy {
 public:
  // How long the Menu waits for a choice before it closes.
  static const uint32_t MENU_TIMEOUT_MS = Menu::TIMEOUT_MS;

  // How long a Key's contact may bounce after it was pressed or released.
  static const uint32_t DEBOUNCE_MS = 30;

  // How long the Picture has to stay the same before it is saved.
  static const uint32_t PICTURE_SAVE_MS = SettingsKeeper::PICTURE_SAVE_MS;

  // Stands for the absence of a Mode number, as those start at 1.
  static const uint8_t NO_MODE = Settings::NO_MODE;

  // The levels of Brightness, numbered from 1.
  static const uint8_t BRIGHTNESS_LEVELS = Menu::LEVELS;
  // Stands for the absence of a level, and means full Brightness.
  static const uint8_t NO_BRIGHTNESS = Settings::NO_BRIGHTNESS;
  // How many Modes the Menu has room for.
  static const uint8_t MODE_LIMIT = Menu::MODE_LIMIT;
  static_assert(MODE_LIMIT == Settings::BEST_SCORES,
                "Each Mode needs a place for its Best Score");

  // `modes` is the ordered list of 1 to MODE_LIMIT Modes and must outlive the Toy. A
  // Mode's position in it determines its number. `seed` determines all
  // randomness.
  Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed);

  // Starts directly in the saved Mode and at the saved Brightness, or in Mode 1
  // and at full Brightness if they do not exist.
  void start(uint32_t now, const Settings &saved = NOTHING_SAVED);
  // Lets the toy go to Sleep, which it otherwise never does. To be called
  // before the first update.
  void turnOnSleep() { sleep_.turnOn(); }

  void keyPressed(uint8_t key, uint32_t now);
  void keyReleased(uint8_t key, uint32_t now);
  void update(uint32_t now);

  // At full Brightness; whoever shows it has to dim it.
  const Frame &frame() const { return frame_; }
  // How much of each channel to show, up to 1. Falls to 0 as the toy goes to
  // Sleep.
  float brightness() const;

  // The number of the Mode that is playing. While the Menu is open, it is still
  // the one it was opened from.
  uint8_t currentMode() const { return settings_.mode(); }

  // Whether the lights are dark and stay so until a Key is pressed.
  bool isAsleep() const { return sleep_.isAsleep(); }

  // Whether nothing happens until the next Key event, so that the clock may
  // stop until then. Not while a Key settles, as a press that is put off needs
  // the clock, nor while there is something to save. Valid after an update.
  bool canStandStill() const {
    return isAsleep() && !settling_ && !settings_.hasSaveRequest();
  }

  // Returns whether there is something to save, and if so, sets it. That is
  // once after the Menu has closed with another Mode or Brightness than before,
  // and once per new Best Score. If the Picture is not as saved, it is also once
  // PICTURE_SAVE_MS have gone by without a change, the Menu opens or the toy has
  // gone to Sleep.
  bool takeSaveRequest(Settings &toSave);

 private:
  // There are two times. `now` is what the Toy is given. Keys settle by it, and
  // it determines when the toy goes to Sleep. `modeTime` is for the Mode and
  // the Menu, and stands still from the start of the fade until a Key wakes the
  // toy.

  // Notes what a Key event reports, and acts on it unless the Key is settling.
  void keyReported(uint8_t key, bool down, uint32_t now);
  // Ends the settling of Keys whose time is over, and acts on the changes that
  // were put off. Each counts as happening when its Key had settled, which is
  // never before anything already handled, and they are taken in that order.
  void endSettling(uint32_t now);
  void acceptChange(uint8_t key, uint32_t now);
  // Brings the Mode or the Menu to where the fade starts, and leaves it there.
  void startFadeIfDue(uint32_t now);
  // Lets presses count again after the one that woke the toy.
  void heedPressesIfAllReleased();
  void handlePress(uint8_t key, uint32_t modeTime);
  void handleRelease(uint8_t key, uint32_t modeTime);

  void updateModeOrMenu(uint32_t modeTime);
  Mode &playingMode() const { return *modes_[currentMode() - 1]; }
  // What the current Mode is given at this time.
  ModeContext contextAt(uint32_t modeTime);
  void startCurrentMode(uint32_t modeTime);
  void drawMenu(uint32_t modeTime);
  // Does what came of a Key event or of the time in the Menu.
  void heedMenu(const Menu::Outcome &outcome, uint32_t modeTime);

  Mode *const *modes_;
  uint8_t modeCount_;
  SettingsKeeper settings_;  // in `modeTime`

  // One bit per Key. A Key settles for DEBOUNCE_MS after an accepted change.
  KeySet reported_ = 0;  // down according to the latest event
  KeySet down_ = 0;      // as accepted, which is all the rest of the Toy sees
  KeySet settling_ = 0;
  uint32_t changedAt_[KEY_COUNT] = {};  // when the latest change was accepted

  Sleep sleep_;
  // From the start of the fade until all Keys are released after waking.
  bool ignoresPresses_ = false;

  // Down since a press the Mode was told of. None while the Menu is open.
  KeySet toldOf_ = 0;

  Menu menu_;  // in `modeTime`
  Frame frame_ = {};
  RandomSource random_;
};
