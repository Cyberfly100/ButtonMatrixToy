#include "SettingsKeeper.h"

static const uint8_t FIRST_MODE = 1;
static const uint8_t FULL_BRIGHTNESS = Settings::BRIGHTNESS_LEVELS;

SettingsKeeper::SettingsKeeper() : bestScore_(current_.bestScores[0]) {
  current_.mode = FIRST_MODE;
  current_.brightness = FULL_BRIGHTNESS;
}

void SettingsKeeper::start(const Settings &saved, Mode *const *modes,
                           uint8_t modeCount) {
  current_ = saved;
  if (current_.mode == Settings::NO_MODE || current_.mode > modeCount) {
    current_.mode = FIRST_MODE;
  }
  if (current_.brightness == Settings::NO_BRIGHTNESS ||
      current_.brightness > Settings::BRIGHTNESS_LEVELS) {
    current_.brightness = FULL_BRIGHTNESS;
  }
  // Those of unknown Modes stay, as later firmware may have saved them.
  for (uint8_t i = 0; i < modeCount && i < Settings::BEST_SCORES; i++) {
    if (current_.bestScores[i] > modes[i]->highestPossibleScore()) {
      current_.bestScores[i] = 0;
    }
  }
  for (uint8_t &color : current_.picture.keys) {
    if (color > Picture::COLORS) color = Picture::DARK;
  }
  saved_ = current_;
  saveRequested_ = false;
  isMenuOpen_ = false;
  startBestScore();
  pictureChange_.settle();
}

void SettingsKeeper::menuOpening() {
  saveIfChanged();  // even what is not due yet, as the Mode will not go on
  isMenuOpen_ = true;
}

void SettingsKeeper::menuClosed() {
  isMenuOpen_ = false;
  saveIfChanged();
  startBestScore();
}

void SettingsKeeper::modeUpdated(uint32_t modeTime) {
  // Saving would interrupt the animation of the Mistake or the celebration.
  if (!bestScore_.isScreenDue(modeTime)) return;
  if (pictureChange_.isPending() &&
      !pictureChange_.isOlderThan(PICTURE_SAVE_MS, modeTime)) {
    return;
  }
  saveIfChanged();
}

void SettingsKeeper::asleep() {
  // Not while the Menu is open, as the player may try several levels, and
  // saving takes time and wears the memory. All else was saved when it opened.
  if (isMenuOpen_) return;
  saveIfChanged();  // even what is not due yet, as the battery may run out
}

bool SettingsKeeper::takeSaveRequest(Settings &toSave) {
  if (!saveRequested_) return false;
  saveRequested_ = false;
  toSave = saved_;
  return true;
}

void SettingsKeeper::startBestScore() {
  const bool isKept = current_.mode <= Settings::BEST_SCORES;
  bestScore_ = BestScore(isKept ? current_.bestScores[current_.mode - 1]
                                : scoreNotKept_);
}

void SettingsKeeper::saveIfChanged() {
  pictureChange_.settle();
  if (current_ == saved_) return;
  saved_ = current_;
  saveRequested_ = true;
}
