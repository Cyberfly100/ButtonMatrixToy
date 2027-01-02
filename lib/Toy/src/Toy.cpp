#include "Toy.h"

#include "Brightness.h"
#include "KeySet.h"
#include "Rainbow.h"

// Of each level. The eye sees much smaller differences than these suggest.
static const float BRIGHTNESSES[Toy::BRIGHTNESS_LEVELS] = {0.1f, 0.25f, 0.5f,
                                                           1.0f};

// The white of the Keys for the levels in the Menu, of 255. The current one
// breathes, and outshines the others so that it stands out at any level.
static const uint8_t LEVEL_WHITES[Toy::BRIGHTNESS_LEVELS] = {10, 20, 35, 60};
static const uint8_t CURRENT_LEVEL_WHITE = 120;
static const uint32_t CURRENT_LEVEL_BREATH_MS = 1500;
static const float CURRENT_LEVEL_BREATH_MINIMUM = 0.1f;

Toy::Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed)
    : modes_(modes), modeCount_(modeCount), random_(seed) {}

void Toy::start(uint32_t now, const Settings &saved) {
  const bool modeExists = saved.mode != NO_MODE && saved.mode <= modeCount_;
  currentIndex_ = modeExists ? saved.mode - 1 : 0;
  const bool levelExists = saved.brightness != NO_BRIGHTNESS &&
                           saved.brightness <= BRIGHTNESS_LEVELS;
  brightness_ = levelExists ? saved.brightness : BRIGHTNESS_LEVELS;
  saved_ = saved;
  saved_.mode = currentIndex_ + 1;
  saved_.brightness = brightness_;
  for (uint8_t i = 0; i < modeCount_; i++) {
    if (saved_.bestScores[i] > modes_[i]->highestPossibleScore()) {
      saved_.bestScores[i] = 0;
    }
  }
  for (uint8_t &color : saved_.picture.keys) {
    if (color > Picture::COLORS) color = Picture::DARK;
  }
  picture_ = saved_.picture;
  saveRequested_ = false;
  reported_ = 0;
  down_ = 0;
  settling_ = 0;
  ignoresPresses_ = false;
  sleep_.start(now);
  startCurrentMode(sleep_.modeTime(now));
}

void Toy::keyPressed(uint8_t key, uint32_t now) { keyReported(key, true, now); }

void Toy::keyReleased(uint8_t key, uint32_t now) {
  keyReported(key, false, now);
}

void Toy::keyReported(uint8_t key, bool down, uint32_t now) {
  if (key >= KEY_COUNT) return;
  endSettling(now);
  if (down) {
    reported_ |= keyBit(key);
  } else {
    reported_ &= ~keyBit(key);
    heedPressesIfAllReleased();
  }
  if ((reported_ ^ down_) & ~settling_ & keyBit(key)) acceptChange(key, now);
}

void Toy::endSettling(uint32_t now) {
  while (true) {
    uint8_t next = KEY_COUNT;
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      if (!(settling_ & keyBit(key))) continue;
      const uint32_t elapsed = now - changedAt_[key];
      if (elapsed < DEBOUNCE_MS) continue;
      if (!((reported_ ^ down_) & keyBit(key))) {
        settling_ &= ~keyBit(key);
      } else if (next == KEY_COUNT || elapsed > now - changedAt_[next]) {
        next = key;
      }
    }
    if (next == KEY_COUNT) return;
    acceptChange(next, changedAt_[next] + DEBOUNCE_MS);
  }
}

void Toy::acceptChange(uint8_t key, uint32_t now) {
  startFadeIfDue(now);
  down_ ^= keyBit(key);
  settling_ |= keyBit(key);
  changedAt_[key] = now;
  const bool isPress = down_ & keyBit(key);
  if (isPress) sleep_.keyPressed(now);
  const uint32_t modeTime = sleep_.modeTime(now);
  closeMenuIfTimedOut(modeTime);
  if (isPress) {
    handlePress(key, modeTime);
  } else {
    handleRelease(key, modeTime);
    heedPressesIfAllReleased();
  }
}

void Toy::startFadeIfDue(uint32_t now) {
  if (!sleep_.beginIfDue(now, modes_[currentIndex_]->sleepWait())) return;
  ignoresPresses_ = true;
  updateModeOrMenu(sleep_.modeTime(now));
}

void Toy::heedPressesIfAllReleased() {
  // A press that is still put off began while another Key was down, so it does
  // not count either.
  if (sleep_.isAwake() && !(down_ | reported_)) ignoresPresses_ = false;
}

void Toy::handlePress(uint8_t key, uint32_t modeTime) {
  if (ignoresPresses_) return;
  const bool allCornersDown = (down_ & ALL_CORNERS) == ALL_CORNERS;
  if (menu_ == Menu::AWAITING_RELEASE) return;
  if (menu_ == Menu::OPEN) {
    // A corner may be the start of a cancel, so it only chooses at release.
    if (!isCorner(key)) {
      choose(key, modeTime);
    } else if (allCornersDown) {
      startCurrentMode(modeTime);
    }
    return;
  }

  // Even if no update came in time, so that it is saved without this press.
  requestPictureSaveIfDue(modeTime);
  const Picture before = picture_;
  toldOf_ |= keyBit(key);
  ModeContext context = contextAt(modeTime);
  modes_[currentIndex_]->keyPressed(key, context);
  notePictureChange(before, modeTime);
  if (isCorner(key) && allCornersDown) openMenu(modeTime);
}

void Toy::handleRelease(uint8_t key, uint32_t modeTime) {
  if (toldOf_ & keyBit(key)) {
    toldOf_ &= ~keyBit(key);
    ModeContext context = contextAt(modeTime);
    modes_[currentIndex_]->keyReleased(key, context);
    return;
  }
  if (!isCorner(key)) return;
  if (menu_ == Menu::OPEN) {
    if (!ignoresPresses_) choose(key, modeTime);
  } else if (menu_ == Menu::AWAITING_RELEASE && !(down_ & ALL_CORNERS)) {
    menu_ = Menu::OPEN;
    menuWaitingSince_ = modeTime;
  }
}

void Toy::update(uint32_t now) {
  endSettling(now);
  startFadeIfDue(now);
  if (sleep_.isAwake()) {
    updateModeOrMenu(sleep_.modeTime(now));
  } else {
    sleep_.updateFade(now);
    // Even if they are not due yet, as the battery may run out.
    if (sleep_.isAsleep()) {
      requestBestScoreSaveIfNew();
      requestPictureSaveIfChanged();
    }
  }
}

void Toy::updateModeOrMenu(uint32_t modeTime) {
  closeMenuIfTimedOut(modeTime);
  if (menu_ != Menu::CLOSED) {
    drawMenu(modeTime);
    return;
  }
  const Picture before = picture_;
  ModeContext context = contextAt(modeTime);
  modes_[currentIndex_]->update(context);
  notePictureChange(before, modeTime);
  requestPictureSaveIfDue(modeTime);
  // Not before, as saving would interrupt the animation of the Mistake or the
  // celebration.
  if (bestScore_.isScreenDue(modeTime)) requestBestScoreSaveIfNew();
}

float Toy::brightness() const {
  return BRIGHTNESSES[brightness_ - 1] * sleep_.level();
}

bool Toy::takeSaveRequest(Settings &toSave) {
  if (!saveRequested_) return false;
  saveRequested_ = false;
  toSave = saved_;
  return true;
}

void Toy::requestSaveIfChanged() {
  const uint8_t mode = currentIndex_ + 1;
  if (mode == saved_.mode && brightness_ == saved_.brightness) return;
  saved_.mode = mode;
  saved_.brightness = brightness_;
  requestSave();
}

void Toy::requestBestScoreSaveIfNew() {
  uint8_t &saved = saved_.bestScores[currentIndex_];
  if (bestScore_.value() == saved) return;
  saved = bestScore_.value();
  requestSave();
}

void Toy::notePictureChange(const Picture &before, uint32_t modeTime) {
  if (!(picture_ == before)) pictureChangedAt_ = modeTime;
}

void Toy::requestPictureSaveIfDue(uint32_t modeTime) {
  if (modeTime - pictureChangedAt_ >= PICTURE_SAVE_MS) {
    requestPictureSaveIfChanged();
  }
}

void Toy::requestPictureSaveIfChanged() {
  if (!(picture_ == saved_.picture)) requestSave();
}

void Toy::requestSave() {
  saved_.picture = picture_;
  saveRequested_ = true;
}

ModeContext Toy::contextAt(uint32_t modeTime) {
  return {modeTime, frame_, random_, bestScore_, picture_};
}

void Toy::startCurrentMode(uint32_t modeTime) {
  menu_ = Menu::CLOSED;
  toldOf_ = 0;
  // Not while the Menu is open, as the player may try several levels, and
  // saving takes time and wears the memory.
  requestSaveIfChanged();
  frame_.clear();
  bestScore_ = BestScore(saved_.bestScores[currentIndex_]);
  ModeContext context = contextAt(modeTime);
  modes_[currentIndex_]->start(context);
}

void Toy::openMenu(uint32_t modeTime) {
  ModeContext context = contextAt(modeTime);
  modes_[currentIndex_]->menuOpening(context);
  // Only now, as that took back the presses for the Menu.
  requestPictureSaveIfChanged();
  requestBestScoreSaveIfNew();  // as the Mode will not go on
  menu_ = Menu::AWAITING_RELEASE;
  toldOf_ = 0;
  menuShownSince_ = modeTime;
  drawMenu(modeTime);
}

void Toy::drawMenu(uint32_t modeTime) {
  frame_.clear();
  // Spread over the whole rainbow, so that few Modes get very different colors.
  for (uint8_t i = 0; i < modeCount_; i++) {
    frame_.keys[i] = rainbow(i * 255 / modeCount_);
  }
  for (uint8_t i = 0; i < BRIGHTNESS_LEVELS; i++) {
    const uint8_t white = LEVEL_WHITES[i];
    frame_.keys[MODE_LIMIT + i] = {white, white, white};
  }
  const float level =
      breath(modeTime - menuShownSince_, CURRENT_LEVEL_BREATH_MS,
             CURRENT_LEVEL_BREATH_MINIMUM);
  const Color current = {CURRENT_LEVEL_WHITE, CURRENT_LEVEL_WHITE,
                         CURRENT_LEVEL_WHITE};
  frame_.keys[MODE_LIMIT + brightness_ - 1] = scaled(current, level);
}

void Toy::choose(uint8_t key, uint32_t modeTime) {
  if (key >= MODE_LIMIT) {
    brightness_ = key - MODE_LIMIT + 1;
    menuShownSince_ = modeTime;  // so that the new level is bright at once
    menuWaitingSince_ = modeTime;
    drawMenu(modeTime);
    return;
  }
  if (key >= modeCount_) return;
  currentIndex_ = key;
  startCurrentMode(modeTime);
}

void Toy::closeMenuIfTimedOut(uint32_t modeTime) {
  if (menu_ == Menu::OPEN && modeTime - menuWaitingSince_ >= MENU_TIMEOUT_MS) {
    startCurrentMode(modeTime);
  }
}
