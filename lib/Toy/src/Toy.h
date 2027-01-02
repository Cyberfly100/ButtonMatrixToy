#pragma once

#include <stdint.h>

#include "Frame.h"
#include "KeySet.h"
#include "Mode.h"
#include "Picture.h"
#include "RandomSource.h"
#include "Sleep.h"

// What the toy remembers through power loss.
struct Settings {
  // Enough for every Mode there can be, so that new ones change nothing.
  static const uint8_t BEST_SCORES = 12;

  uint8_t mode;        // the number of the Mode, or Toy::NO_MODE
  uint8_t brightness;  // the level, or Toy::NO_BRIGHTNESS
  // Of each Mode in order. 0 if it has none, be it yet or because it keeps no
  // score.
  uint8_t bestScores[BEST_SCORES];
  Picture picture;  // colors that do not exist count as dark
};

// The hardware-independent core of the toy: Key events and the current time
// go in, the colors of the Keys and the Brightness come out.
class Toy {
 public:
  // How long the Menu waits once its opening corners are released, and
  // again after each choice of a Brightness.
  static const uint32_t MENU_TIMEOUT_MS = 10000;

  // How long a Key's contact may bounce after it was pressed or released.
  static const uint32_t DEBOUNCE_MS = 30;

  // How long the Picture has to stay the same before it is saved, so that a
  // player who goes on painting does not wear the memory.
  static const uint32_t PICTURE_SAVE_MS = 10000;

  // Stands for the absence of a Mode number, as those start at 1.
  static const uint8_t NO_MODE = 0;

  // The levels of Brightness, numbered from 1. The bottom row of the Menu has
  // one Key for each, from left to right.
  static const uint8_t BRIGHTNESS_LEVELS = 4;
  // Stands for the absence of a level, and means full Brightness.
  static const uint8_t NO_BRIGHTNESS = 0;
  // The other Keys of the Menu are for Modes.
  static const uint8_t MODE_LIMIT = KEY_COUNT - BRIGHTNESS_LEVELS;
  static_assert(MODE_LIMIT == Settings::BEST_SCORES,
                "Each Mode needs a place for its Best Score");

  // `modes` is the ordered list of 1 to MODE_LIMIT Modes and must outlive the Toy. A
  // Mode's position in it determines its number. `seed` determines all
  // randomness.
  Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed);

  // Starts directly in the saved Mode and at the saved Brightness, or in Mode 1
  // and at full Brightness if they do not exist.
  void start(uint32_t now,
             const Settings &saved = {NO_MODE, NO_BRIGHTNESS, {}, {}});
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

  // Whether the lights are dark and stay so until a Key is pressed.
  bool isAsleep() const { return sleep_.isAsleep(); }

  // Whether nothing happens until the next Key event, so that the clock may
  // stop until then. Not while a Key settles, as a press that is put off needs
  // the clock, nor while there is something to save. Valid after an update.
  bool canStandStill() const {
    return isAsleep() && !settling_ && !saveRequested_;
  }

  // Returns whether there is something to save, and if so, sets it. That is once
  // after the Menu has closed with another Mode or Brightness than before, once
  // per new Best Score, and once the Picture has stayed different from the saved
  // one for PICTURE_SAVE_MS, or the Menu opens or the toy falls asleep earlier.
  bool takeSaveRequest(Settings &toSave);

 private:
  enum class Menu {
    CLOSED,
    AWAITING_RELEASE,  // shown, but the corners that opened it are still down
    OPEN,
  };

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
  // What the current Mode is given at this time.
  ModeContext contextAt(uint32_t modeTime);
  void startCurrentMode(uint32_t modeTime);
  void openMenu(uint32_t modeTime);
  void drawMenu(uint32_t modeTime);
  // Starts the Mode or sets the Brightness of a Key in the Menu, if it has one.
  void choose(uint8_t key, uint32_t modeTime);
  void requestSaveIfChanged();
  void requestBestScoreSaveIfNew();
  // To be called with the Picture from before each call of the Mode that may
  // have changed it.
  void notePictureChange(const Picture &before, uint32_t modeTime);
  void requestPictureSaveIfDue(uint32_t modeTime);
  void requestPictureSaveIfChanged();
  // Every save goes through this, so that none brings back an old Picture.
  void requestSave();
  void closeMenuIfTimedOut(uint32_t modeTime);

  Mode *const *modes_;
  uint8_t modeCount_;
  uint8_t currentIndex_ = 0;  // one less than the Mode number
  uint8_t brightness_ = BRIGHTNESS_LEVELS;  // the level
  Settings saved_ = {NO_MODE, NO_BRIGHTNESS, {}, {}};  // or about to be
  bool saveRequested_ = false;
  BestScore bestScore_{0};  // of the current Mode
  Picture picture_ = {};  // as it is now, unlike the one in `saved_`
  // In `modeTime`. Only matters while the Picture differs from the saved one.
  uint32_t pictureChangedAt_ = 0;

  // One bit per Key. A Key settles for DEBOUNCE_MS after an accepted change.
  KeySet reported_ = 0;  // down according to the latest event
  KeySet down_ = 0;      // as accepted, which is all the rest of the Toy sees
  KeySet settling_ = 0;
  uint32_t changedAt_[KEY_COUNT] = {};  // when the latest change was accepted

  Sleep sleep_;
  // From the start of the fade until all Keys are released after waking.
  bool ignoresPresses_ = false;

  // Down since a press the Mode was told of. None while the Menu is shown.
  KeySet toldOf_ = 0;

  Menu menu_ = Menu::CLOSED;
  // Both of these in `modeTime`.
  uint32_t menuShownSince_ = 0;
  // When the opening corners were released or a Brightness was last chosen.
  uint32_t menuWaitingSince_ = 0;
  Frame frame_ = {};
  RandomSource random_;
};
