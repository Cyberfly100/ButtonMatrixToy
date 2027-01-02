#include "Paint.h"

#include "Brightness.h"
#include "RunEnd.h"

// In the order in which presses step through them. At every level of
// Brightness, any two are farther apart than Pairs ever brings its colors, and
// none draws more current than white. To be tuned on the board.
static const Color PAINT_COLORS[Picture::COLORS] = {
    {255, 0, 0},    // red
    {240, 60, 0},   // orange
    {195, 165, 0},  // yellow
    {0, 255, 0},    // green
    {0, 205, 155},  // turquoise, with less blue to keep it apart from white
    {0, 0, 255},    // blue
    {150, 0, 210},  // violet
    RunEnd::WHITE,
};

static const uint8_t RED = 1;

void Paint::start(ModeContext &context) {
  brush_ = RED;
  beforePress_ = context.picture;
  held_ = 0;
  toErase_ = 0;
  clearingKey_ = NO_KEY;
  clearedBy_ = NO_KEY;
  showsColors_ = context.picture.isEmpty();
  startedAt_ = context.now;
  draw(context);
}

void Paint::update(ModeContext &context) {
  // Remembered, as they would come back once the clock has wrapped around.
  if (context.now - startedAt_ >= SHOW_COLORS_MS) showsColors_ = false;
  endHolding(context);
  draw(context);
}

void Paint::keyPressed(uint8_t key, ModeContext &context) {
  endHolding(context);
  showsColors_ = false;
  clearingKey_ = key;
  if (held_) clearingKey_ = NO_KEY;
  held_ |= keyBit(key);
  // A corner may be pressed for the Menu, so it only counts at its release.
  if (!isCorner(key)) paintedSinceClear_ |= keyBit(key);
  toErase_ |= keyBit(key);
  pressedAt_[key] = context.now;
  pressNumber_[key] = ++presses_;
  brushBefore_[key] = brush_;
  uint8_t &painted = context.picture.keys[key];
  beforePress_.keys[key] = painted;
  if (painted == brush_) brush_ = brush_ % Picture::COLORS + 1;
  painted = brush_;
  context.pictureChange.report(context.now);
  draw(context);
}

void Paint::keyReleased(uint8_t key, ModeContext &context) {
  endHolding(context);
  held_ &= ~keyBit(key);
  toErase_ &= ~keyBit(key);
  paintedSinceClear_ |= keyBit(key);
  if (key == clearingKey_) clearingKey_ = NO_KEY;
  if (key == clearedBy_) clearedBy_ = NO_KEY;
  draw(context);
}

void Paint::endHolding(ModeContext &context) {
  while (toErase_) {
    // The one pressed first, as the Brush has to go back step by step.
    uint8_t next = firstOf(toErase_);
    for (uint8_t key = next + 1; key < KEY_COUNT; key++) {
      if ((toErase_ & keyBit(key)) &&
          presses_ - pressNumber_[key] > presses_ - pressNumber_[next]) {
        next = key;
      }
    }
    if (context.now - pressedAt_[next] < ERASE_AFTER_MS) break;
    erase(next, context);
  }
  // After erasing, as the Key goes dark first and no other one is held.
  if (isClearing() &&
      context.now - pressedAt_[clearingKey_] >= CLEAR_AFTER_MS) {
    clear(clearingKey_, context);
  }
}

// Leaves the Brush as if the Key had not been pressed. A color chosen since
// then stays, but if the next press is erased as well, the Brush goes back to
// what it was before both.
void Paint::erase(uint8_t key, ModeContext &context) {
  toErase_ &= ~keyBit(key);
  context.picture.keys[key] = Picture::DARK;
  context.pictureChange.report(pressedAt_[key] + ERASE_AFTER_MS);
  if (pressNumber_[key] == presses_) brush_ = brushBefore_[key];
  for (uint8_t other = 0; other < KEY_COUNT; other++) {
    if (pressNumber_[other] == pressNumber_[key] + 1) {
      brushBefore_[other] = brushBefore_[key];
    }
  }
}

void Paint::clear(uint8_t key, ModeContext &context) {
  clearingKey_ = NO_KEY;
  if (isCorner(key)) {
    clearedBy_ = key;
    beforeClear_ = context.picture;
    beforeClear_.keys[key] = beforePress_.keys[key];
    paintedSinceClear_ = 0;
  }
  if (!context.picture.isEmpty()) {
    context.pictureChange.report(pressedAt_[key] + CLEAR_AFTER_MS);
  }
  context.picture = {};
  beforePress_ = {};
}

// Each corner that was pressed since the start is still down from its latest
// press, which was for the Menu.
void Paint::menuOpening(ModeContext &context) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    uint8_t &painted = context.picture.keys[key];
    if (isCorner(key)) painted = beforePress_.keys[key];
    if (clearedBy_ != NO_KEY && !(paintedSinceClear_ & keyBit(key))) {
      painted = beforeClear_.keys[key];
    }
  }
}

float Paint::level(uint32_t now) const {
  if (!isClearing()) return 1;
  const uint32_t heldFor = now - pressedAt_[clearingKey_];
  if (heldFor < FLICKER_AFTER_MS) return 1;
  const bool isDimmed =
      (heldFor - FLICKER_AFTER_MS) % FLICKER_MS < FLICKER_MS / 2;
  return isDimmed ? FLICKER_DIM_LEVEL : 1;
}

void Paint::draw(ModeContext &context) const {
  if (showsColors_) {
    drawColors(context.frame, context.now - startedAt_);
    return;
  }
  const float shown = level(context.now);
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const uint8_t color = context.picture.keys[key];
    context.frame.keys[key] =
        color == Picture::DARK ? OFF : scaled(PAINT_COLORS[color - 1], shown);
  }
}

void Paint::drawColors(Frame &frame, uint32_t elapsed) const {
  for (uint8_t i = 0; i < Picture::COLORS; i++) {
    if (elapsed >= i * COLOR_STEP_MS) frame.keys[i] = PAINT_COLORS[i];
  }
}
