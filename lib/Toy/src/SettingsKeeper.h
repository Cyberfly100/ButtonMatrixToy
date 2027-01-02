#pragma once

#include <stdint.h>

#include "BestScore.h"
#include "Mode.h"
#include "Picture.h"
#include "PictureChange.h"
#include "Settings.h"

// The Settings as they are now and as they were last saved. Is told what
// happens and decides when to save. Each save has all that is unsaved, so that
// none brings back an old value. `modeTime` stands still during Sleep.
class SettingsKeeper {
 public:
  // How long the Picture has to stay the same before it is saved, so that a
  // player who goes on painting does not wear the memory.
  static const uint32_t PICTURE_SAVE_MS = 10000;

  SettingsKeeper();
  SettingsKeeper(const SettingsKeeper &) = delete;  // as it points into itself
  SettingsKeeper &operator=(const SettingsKeeper &) = delete;

  // Takes over what was saved, except for values that do not exist: it is then
  // Mode 1, full Brightness, no Best Score or a dark Key. That alone is nothing
  // to save.
  void start(const Settings &saved, Mode *const *modes, uint8_t modeCount);

  uint8_t mode() const { return current_.mode; }              // from 1
  uint8_t brightness() const { return current_.brightness; }  // from 1

  // For the Mode that is playing, which may change them.
  BestScore &bestScore() { return bestScore_; }
  Picture &picture() { return current_.picture; }
  PictureChange &pictureChange() { return pictureChange_; }

  // Once the Mode was told, as it may take back presses for the Menu.
  void menuOpening();
  // Only while the Menu is open, and saved once it has closed. Each has to
  // exist.
  void chooseMode(uint8_t number) { current_.mode = number; }
  void chooseBrightness(uint8_t level) { current_.brightness = level; }
  // Before the Mode starts again or another one starts.
  void menuClosed();
  // After each update of the Mode.
  void modeUpdated(uint32_t modeTime);
  // Once the lights are dark. May be repeated.
  void asleep();

  bool hasSaveRequest() const { return saveRequested_; }
  // Returns whether there is something to save, and if so, sets it.
  bool takeSaveRequest(Settings &toSave);

 private:
  void startBestScore();
  void saveIfChanged();

  Settings current_ = NOTHING_SAVED;
  Settings saved_ = NOTHING_SAVED;  // or about to be
  bool saveRequested_ = false;
  bool isMenuOpen_ = false;
  BestScore bestScore_;  // of the current Mode, in `current_` if it is kept
  // Stands in for that of a Mode beyond Settings::BEST_SCORES.
  uint8_t scoreNotKept_ = 0;
  PictureChange pictureChange_;
};
