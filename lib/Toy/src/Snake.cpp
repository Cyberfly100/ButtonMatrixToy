#include "Snake.h"

static const Color HEAD_COLOR = {255, 0, 0};
static const Color BODY_COLOR = {0, 255, 0};

// Directions are numbered clockwise: up, right, down, left.
static const uint8_t DIRECTIONS = 4;
static const uint8_t BACK = 2;

// The next Key in a direction, re-entering at the opposite edge.
static uint8_t neighbor(uint8_t key, uint8_t direction) {
  static const uint8_t SIDE = 4;
  static const uint8_t ROW_STEP[DIRECTIONS] = {SIDE - 1, 0, 1, 0};
  static const uint8_t COLUMN_STEP[DIRECTIONS] = {0, 1, 0, SIDE - 1};
  const uint8_t row = (key / SIDE + ROW_STEP[direction]) % SIDE;
  const uint8_t column = (key % SIDE + COLUMN_STEP[direction]) % SIDE;
  return row * SIDE + column;
}

void Snake::start(ModeContext &context) {
  const uint8_t direction = context.random.below(DIRECTIONS);
  keys_[0] = context.random.below(KEY_COUNT);
  for (uint8_t i = 1; i < LENGTH; i++) {
    keys_[i] = neighbor(keys_[i - 1], (direction + BACK) % DIRECTIONS);
  }
  steppedAt_ = context.now;
  draw(context.frame);
}

void Snake::update(ModeContext &context) {
  if (context.now - steppedAt_ < STARTING_STEP_MS) return;
  // Counted from when the step was due, so that late updates do not add up.
  steppedAt_ += STARTING_STEP_MS;
  step(context.random);
  draw(context.frame);
}

void Snake::keyPressed(uint8_t, ModeContext &) {}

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
