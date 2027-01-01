#include "Toy.h"

#include "Rainbow.h"

static const uint16_t ALL_CORNERS = 1 << 0 | 1 << 3 | 1 << 12 | 1 << 15;

static uint16_t keyBit(uint8_t key) { return 1u << key; }
static bool isCorner(uint8_t key) { return keyBit(key) & ALL_CORNERS; }

Toy::Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed)
    : modes_(modes), modeCount_(modeCount), random_(seed) {}

void Toy::start(uint32_t now, uint8_t savedMode) {
  const bool exists = savedMode != NO_MODE && savedMode <= modeCount_;
  currentIndex_ = exists ? savedMode - 1 : 0;
  reported_ = 0;
  down_ = 0;
  settling_ = 0;
  startCurrentMode(now);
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
  down_ ^= keyBit(key);
  settling_ |= keyBit(key);
  changedAt_[key] = now;
  closeMenuIfTimedOut(now);
  if (down_ & keyBit(key)) {
    handlePress(key, now);
  } else {
    handleRelease(key, now);
  }
}

void Toy::handlePress(uint8_t key, uint32_t now) {
  const bool allCornersDown = (down_ & ALL_CORNERS) == ALL_CORNERS;
  if (menu_ == Menu::AWAITING_RELEASE) return;
  if (menu_ == Menu::OPEN) {
    // A corner may be the start of a cancel, so it only chooses at release.
    if (!isCorner(key)) {
      chooseMode(key, now);
    } else if (allCornersDown) {
      startCurrentMode(now);
    }
    return;
  }

  ModeContext context = contextAt(now);
  modes_[currentIndex_]->keyPressed(key, context);
  if (isCorner(key) && allCornersDown) openMenu();
}

void Toy::handleRelease(uint8_t key, uint32_t now) {
  if (!isCorner(key)) return;
  if (menu_ == Menu::OPEN) {
    chooseMode(key, now);
  } else if (menu_ == Menu::AWAITING_RELEASE && !(down_ & ALL_CORNERS)) {
    menu_ = Menu::OPEN;
    menuOpenSince_ = now;
  }
}

void Toy::update(uint32_t now) {
  endSettling(now);
  closeMenuIfTimedOut(now);
  if (menu_ != Menu::CLOSED) return;
  ModeContext context = contextAt(now);
  modes_[currentIndex_]->update(context);
}

uint8_t Toy::takeSaveRequest() {
  const uint8_t number = saveRequest_;
  saveRequest_ = NO_MODE;
  return number;
}

ModeContext Toy::contextAt(uint32_t now) { return {now, frame_, random_}; }

void Toy::startCurrentMode(uint32_t now) {
  menu_ = Menu::CLOSED;
  frame_.clear();
  ModeContext context = contextAt(now);
  modes_[currentIndex_]->start(context);
}

void Toy::openMenu() {
  menu_ = Menu::AWAITING_RELEASE;
  frame_.clear();
  // Spread over the whole rainbow, so that few Modes get very different colors.
  for (uint8_t i = 0; i < modeCount_; i++) {
    frame_.keys[i] = rainbow(i * 255 / modeCount_);
  }
}

void Toy::chooseMode(uint8_t key, uint32_t now) {
  if (key >= modeCount_) return;
  if (key != currentIndex_) saveRequest_ = key + 1;
  currentIndex_ = key;
  startCurrentMode(now);
}

void Toy::closeMenuIfTimedOut(uint32_t now) {
  if (menu_ == Menu::OPEN && now - menuOpenSince_ >= MENU_TIMEOUT_MS) {
    startCurrentMode(now);
  }
}
