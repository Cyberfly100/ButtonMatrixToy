#include "Snake.h"

#include <math.h>

#include "Rainbow.h"

static const Color HEAD_COLOR = {255, 0, 0};
static const Color BODY_COLOR = {0, 255, 0};

// How many Keys wide the ring of the ripple is. It holds one whole rainbow.
static const float RIPPLE_WIDTH = 2.5f;

static const uint8_t SIDE = 4;  // Keys per row and per column

// Directions are numbered clockwise: up, right, down, left.
static const uint8_t DIRECTIONS = 4;
static const uint8_t BACK = 2;

// The next Key in a direction, re-entering at the opposite edge.
static uint8_t neighbor(uint8_t key, uint8_t direction) {
  static const uint8_t ROW_STEP[DIRECTIONS] = {SIDE - 1, 0, 1, 0};
  static const uint8_t COLUMN_STEP[DIRECTIONS] = {0, 1, 0, SIDE - 1};
  const uint8_t row = (key / SIDE + ROW_STEP[direction]) % SIDE;
  const uint8_t column = (key % SIDE + COLUMN_STEP[direction]) % SIDE;
  return row * SIDE + column;
}

// The straight-line distance between two Keys, not going over the edges.
static float distance(uint8_t a, uint8_t b) {
  const int rows = a / SIDE - b / SIDE;
  const int columns = a % SIDE - b % SIDE;
  return sqrtf(rows * rows + columns * columns);
}

void Snake::start(ModeContext &context) {
  stepMs_ = STARTING_STEP_MS;
  place(context);
}

// Shows a new Snake at a random position and direction.
void Snake::place(ModeContext &context) {
  rippling_ = false;
  leftKey_ = NO_KEY;
  const uint8_t direction = context.random.below(DIRECTIONS);
  keys_[0] = context.random.below(KEY_COUNT);
  for (uint8_t i = 1; i < LENGTH; i++) {
    keys_[i] = neighbor(keys_[i - 1], (direction + BACK) % DIRECTIONS);
  }
  steppedAt_ = context.now;
  draw(context.frame);
}

void Snake::update(ModeContext &context) {
  if (rippling_) {
    if (context.now - caughtAt_ < RIPPLE_MS) {
      drawRipple(context);
    } else {
      place(context);
    }
    return;
  }
  if (context.now - steppedAt_ < stepMs_) return;
  // Counted from when the step was due, so that late updates do not add up.
  steppedAt_ += stepMs_;
  leftKey_ = keys_[0];
  leftAt_ = context.now;
  step(context.random);
  draw(context.frame);
}

void Snake::keyPressed(uint8_t key, ModeContext &context) {
  if (rippling_) return;
  if (isCatch(key, context.now)) catchAt(key, context);
}

bool Snake::isCatch(uint8_t key, uint32_t now) const {
  return key == keys_[0] || (key == leftKey_ && now - leftAt_ < GRACE_MS);
}

void Snake::catchAt(uint8_t key, ModeContext &context) {
  rippling_ = true;
  caughtKey_ = key;
  caughtAt_ = context.now;
  speedUp();
  drawRipple(context);
}

void Snake::speedUp() {
  // Rounded to the nearest millisecond.
  stepMs_ = (stepMs_ * (100 - SPEED_UP_PERCENT) + 50) / 100;
  if (stepMs_ < MINIMUM_STEP_MS) stepMs_ = MINIMUM_STEP_MS;
}

// A ring that grows from the caught Key until it has left the whole grid.
void Snake::drawRipple(ModeContext &context) const {
  float farthest = 0;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    farthest = fmaxf(farthest, distance(caughtKey_, key));
  }
  const float progress =
      static_cast<float>(context.now - caughtAt_) / RIPPLE_MS;
  const float front = progress * (farthest + RIPPLE_WIDTH);

  context.frame.clear();
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const float behind = (front - distance(caughtKey_, key)) / RIPPLE_WIDTH;
    if (behind < 0 || behind >= 1) continue;
    context.frame.keys[key] = rainbow(static_cast<uint8_t>(behind * 255));
  }
}

void Snake::step(RandomSource &random) {
  // Longer Snakes could start on top of themselves or get stuck.
  static_assert(LENGTH >= 2 && LENGTH <= 4, "The Snake has 2 to 4 Keys");

  uint8_t free[DIRECTIONS];
  uint8_t freeCount = 0;
  for (uint8_t direction = 0; direction < DIRECTIONS; direction++) {
    // Never back, which is always occupied by the Body.
    if (!occupies(neighbor(keys_[0], direction))) free[freeCount++] = direction;
  }

  const uint8_t next = neighbor(keys_[0], free[random.below(freeCount)]);
  for (uint8_t i = LENGTH - 1; i > 0; i--) keys_[i] = keys_[i - 1];
  keys_[0] = next;
}

bool Snake::occupies(uint8_t key) const {
  for (uint8_t occupied : keys_) {
    if (occupied == key) return true;
  }
  return false;
}

void Snake::draw(Frame &frame) const {
  frame.clear();
  for (uint8_t i = 1; i < LENGTH; i++) frame.keys[keys_[i]] = BODY_COLOR;
  frame.keys[keys_[0]] = HEAD_COLOR;
}
