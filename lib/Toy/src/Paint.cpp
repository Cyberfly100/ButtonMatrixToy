#include "Paint.h"

#include "KeySet.h"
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
  showsColors_ = context.picture.isEmpty();
  startedAt_ = context.now;
  draw(context);
}

void Paint::update(ModeContext &context) {
  // Remembered, as they would come back once the clock has wrapped around.
  if (context.now - startedAt_ >= SHOW_COLORS_MS) showsColors_ = false;
  draw(context);
}

void Paint::keyPressed(uint8_t key, ModeContext &context) {
  showsColors_ = false;
  uint8_t &painted = context.picture.keys[key];
  beforePress_.keys[key] = painted;
  if (painted == brush_) brush_ = brush_ % Picture::COLORS + 1;
  painted = brush_;
  draw(context);
}

// Each corner that was pressed since the start is still down from its latest
// press, which was for the Menu.
void Paint::menuOpening(ModeContext &context) {
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (isCorner(key)) context.picture.keys[key] = beforePress_.keys[key];
  }
}

void Paint::draw(ModeContext &context) const {
  if (showsColors_) {
    drawColors(context.frame, context.now - startedAt_);
    return;
  }
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const uint8_t color = context.picture.keys[key];
    context.frame.keys[key] =
        color == Picture::DARK ? OFF : PAINT_COLORS[color - 1];
  }
}

void Paint::drawColors(Frame &frame, uint32_t elapsed) const {
  for (uint8_t i = 0; i < Picture::COLORS; i++) {
    if (elapsed >= i * COLOR_STEP_MS) frame.keys[i] = PAINT_COLORS[i];
  }
}
