#include "Toy.h"

// Of each level. The eye sees much smaller differences than these suggest.
static const float BRIGHTNESSES[Toy::BRIGHTNESS_LEVELS] = {0.1f, 0.25f, 0.5f,
                                                           1.0f};

Toy::Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed)
    : modes_(modes), modeCount_(modeCount), menu_(modeCount), random_(seed) {}

void Toy::start(uint32_t now, const Settings &saved) {
  const bool modeExists = saved.mode != NO_MODE && saved.mode <= modeCount_;
  currentIndex_ = modeExists ? saved.mode - 1 : 0;
  const bool levelExists = saved.brightness != NO_BRIGHTNESS &&
                           saved.brightness <= BRIGHTNESS_LEVELS;
  brightness_ = levelExists ? saved.brightness : BRIGHTNESS_LEVELS;
  saved_ = saved;
  saved_.mode = currentMode();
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
  pictureChange_.settle();
  saveRequested_ = false;
  reported_ = 0;
  down_ = 0;
  settling_ = 0;
  ignoresPresses_ = false;
  menu_ = Menu(modeCount_);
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
  heedMenu(menu_.update(modeTime), modeTime);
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
  if (!menu_.isOpen()) {
    // If no update came in time, the Picture still has to be saved without this
    // press, but with what holding Keys did to it before.
    if (pictureChange_.isPending()) updateModeOrMenu(modeTime);
    toldOf_ |= keyBit(key);
    ModeContext context = contextAt(modeTime);
    modes_[currentIndex_]->keyPressed(key, context);
  }
  // Only now, as the Mode is also told of the press that opens the Menu.
  heedMenu(menu_.keyPressed(key, down_, modeTime), modeTime);
}

void Toy::handleRelease(uint8_t key, uint32_t modeTime) {
  if (toldOf_ & keyBit(key)) {
    toldOf_ &= ~keyBit(key);
    ModeContext context = contextAt(modeTime);
    modes_[currentIndex_]->keyReleased(key, context);
    return;
  }
  heedMenu(menu_.keyReleased(key, down_, modeTime), modeTime);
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
  heedMenu(menu_.update(modeTime), modeTime);
  if (menu_.isOpen()) {
    drawMenu(modeTime);
    return;
  }
  ModeContext context = contextAt(modeTime);
  modes_[currentIndex_]->update(context);
  if (pictureChange_.isOlderThan(PICTURE_SAVE_MS, modeTime)) {
    requestPictureSaveIfChanged();
  }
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
  if (currentMode() == saved_.mode && brightness_ == saved_.brightness) return;
  saved_.mode = currentMode();
  saved_.brightness = brightness_;
  requestSave();
}

void Toy::requestBestScoreSaveIfNew() {
  uint8_t &saved = saved_.bestScores[currentIndex_];
  if (bestScore_.value() == saved) return;
  saved = bestScore_.value();
  requestSave();
}

void Toy::requestPictureSaveIfChanged() {
  pictureChange_.settle();
  if (!(picture_ == saved_.picture)) requestSave();
}

void Toy::requestSave() {
  saved_.picture = picture_;
  saveRequested_ = true;
}

ModeContext Toy::contextAt(uint32_t modeTime) {
  return {modeTime, frame_, random_, bestScore_, picture_, pictureChange_};
}

void Toy::startCurrentMode(uint32_t modeTime) {
  toldOf_ = 0;
  // Not while the Menu is open, as the player may try several levels, and
  // saving takes time and wears the memory.
  requestSaveIfChanged();
  frame_.clear();
  bestScore_ = BestScore(saved_.bestScores[currentIndex_]);
  ModeContext context = contextAt(modeTime);
  modes_[currentIndex_]->start(context);
}

void Toy::drawMenu(uint32_t modeTime) {
  menu_.draw(frame_, brightness_, modeTime);
}

void Toy::heedMenu(const Menu::Outcome &outcome, uint32_t modeTime) {
  switch (outcome.kind) {
    case Menu::Outcome::NOTHING:
      break;
    case Menu::Outcome::OPENED: {
      ModeContext context = contextAt(modeTime);
      modes_[currentIndex_]->menuOpening(context);
      // Only now, as that took back the presses for the Menu.
      requestPictureSaveIfChanged();
      requestBestScoreSaveIfNew();  // as the Mode will not go on
      toldOf_ = 0;
      drawMenu(modeTime);
      break;
    }
    case Menu::Outcome::MODE_CHOSEN:
      currentIndex_ = outcome.number - 1;
      startCurrentMode(modeTime);
      break;
    case Menu::Outcome::CLOSED:
      startCurrentMode(modeTime);
      break;
    case Menu::Outcome::LEVEL_CHOSEN:
      brightness_ = outcome.number;
      drawMenu(modeTime);
      break;
  }
}
