#include "Toy.h"

#include "Rainbow.h"

static const uint16_t ALL_CORNERS = 1 << 0 | 1 << 3 | 1 << 12 | 1 << 15;

static uint16_t cornerBit(uint8_t key) { return (1u << key) & ALL_CORNERS; }

Toy::Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed)
    : modes_(modes), modeCount_(modeCount), random_(seed) {}

void Toy::start(uint32_t now, uint8_t savedMode) {
  const bool exists = savedMode != NO_MODE && savedMode <= modeCount_;
  currentIndex_ = exists ? savedMode - 1 : 0;
  cornersDown_ = 0;
  startCurrentMode(now);
}

void Toy::keyPressed(uint8_t key, uint32_t now) {
  if (key >= KEY_COUNT) return;
  closeMenuIfTimedOut(now);
  cornersDown_ |= cornerBit(key);
  if (menu_ == Menu::AWAITING_RELEASE) return;
  if (menu_ == Menu::OPEN) {
    // A corner may be the start of a cancel, so it only chooses at release.
    if (!cornerBit(key)) {
      chooseMode(key, now);
    } else if (cornersDown_ == ALL_CORNERS) {
      startCurrentMode(now);
    }
    return;
  }

  ModeContext context = contextAt(now);
  modes_[currentIndex_]->keyPressed(key, context);
  if (cornerBit(key) && cornersDown_ == ALL_CORNERS) openMenu();
}

void Toy::keyReleased(uint8_t key, uint32_t now) {
  if (key >= KEY_COUNT || !(cornersDown_ & cornerBit(key))) return;
  closeMenuIfTimedOut(now);
  cornersDown_ &= ~cornerBit(key);
  if (menu_ == Menu::OPEN) {
    chooseMode(key, now);
  } else if (menu_ == Menu::AWAITING_RELEASE && cornersDown_ == 0) {
    menu_ = Menu::OPEN;
    menuOpenSince_ = now;
  }
}

void Toy::update(uint32_t now) {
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
