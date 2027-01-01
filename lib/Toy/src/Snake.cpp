#include "Snake.h"

#include <math.h>

#include "Rainbow.h"

static const Color HEAD_COLOR = {255, 0, 0};
static const Color BODY_COLOR = {0, 255, 0};
static const Color MISS_COLOR = {Snake::MISS_FLASH_BRIGHTNESS,
                                 Snake::MISS_FLASH_BRIGHTNESS,
                                 Snake::MISS_FLASH_BRIGHTNESS};
static const Color RESET_COLOR = {Snake::RESET_FLASH_BRIGHTNESS, 0, 0};

// How many Keys wide the ring of the ripple is. It holds one whole rainbow.
static const float RIPPLE_WIDTH = 2.5f;

static const uint8_t SIDE = 4;  // Keys per row and per column

// Directions are numbered clockwise: up, right, down, left.
static const uint8_t DIRECTIONS = 4;
static const uint8_t BACK = 2;

static const uint8_t OUTSIDE = KEY_COUNT;  // stands for beyond the edges

// The next Key in a direction, or OUTSIDE.
static uint8_t neighbor(uint8_t key, uint8_t direction) {
  const uint8_t row = key / SIDE;
  const uint8_t column = key % SIDE;
  switch (direction) {
    case 0:
      return row > 0 ? key - SIDE : OUTSIDE;
    case 1:
      return column < SIDE - 1 ? key + 1 : OUTSIDE;
    case 2:
      return row < SIDE - 1 ? key + SIDE : OUTSIDE;
    default:
      return column > 0 ? key - 1 : OUTSIDE;
  }
}

// The straight-line distance between two Keys.
static float distance(uint8_t a, uint8_t b) {
  const int rows = a / SIDE - b / SIDE;
  const int columns = a % SIDE - b % SIDE;
  return sqrtf(rows * rows + columns * columns);
}

void Snake::start(ModeContext &context) {
  stepMs_ = STARTING_STEP_MS;
  misses_ = 0;
  place(context);
}

// Shows a new Snake at a random position and direction.
void Snake::place(ModeContext &context) {
  rippling_ = false;
  flash_ = Flash::NONE;
  leftKey_ = NO_KEY;
  // Half of all places have room for the Body, so this takes two tries or so.
  uint8_t head, direction;
  do {
    head = context.random.below(KEY_COUNT);
    direction = context.random.below(DIRECTIONS);
  } while (!layOut(head, direction));
  steppedAt_ = context.now;
  draw(context.frame);
}

// Puts the Body in a straight line behind the Head. Returns whether it fits.
bool Snake::layOut(uint8_t head, uint8_t direction) {
  keys_[0] = head;
  for (uint8_t i = 1; i < LENGTH; i++) {
    keys_[i] = neighbor(keys_[i - 1], (direction + BACK) % DIRECTIONS);
    if (keys_[i] == OUTSIDE) return false;
  }
  return true;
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
  bool changed = endFlashIfOver(context.now);
  if (context.now - steppedAt_ >= stepMs_) {
    // Counted from when the step was due, so that late updates do not add up.
    steppedAt_ += stepMs_;
    leftKey_ = keys_[0];
    leftAt_ = context.now;
    step(context.random);
    changed = true;
  }
  if (changed) draw(context.frame);
}

void Snake::keyPressed(uint8_t key, ModeContext &context) {
  if (rippling_) return;
  if (isCatch(key, context.now)) {
    catchAt(key, context);
  } else {
    miss(context);
  }
}

void Snake::miss(ModeContext &context) {
  endFlashIfOver(context.now);
  misses_++;
  if (misses_ == MISS_LIMIT) {
    misses_ = 0;
    // Also lengthens the step in progress, so the Snake does not jump.
    stepMs_ = STARTING_STEP_MS;
    flash_ = Flash::RESET;
  } else if (flash_ == Flash::RESET) {
    return;  // it is not cut short, so that the player notices it
  } else {
    flash_ = Flash::MISS;
  }
  flashedAt_ = context.now;
  draw(context.frame);
}

// Returns whether a flash has just ended.
bool Snake::endFlashIfOver(uint32_t now) {
  if (flash_ == Flash::NONE) return false;
  const uint32_t duration =
      flash_ == Flash::RESET ? RESET_FLASH_MS : MISS_FLASH_MS;
  if (now - flashedAt_ < duration) return false;
  flash_ = Flash::NONE;
  return true;
}

bool Snake::isCatch(uint8_t key, uint32_t now) const {
  return key == keys_[0] || (key == leftKey_ && now - leftAt_ < GRACE_MS);
}

void Snake::catchAt(uint8_t key, ModeContext &context) {
  rippling_ = true;
  caughtKey_ = key;
  caughtAt_ = context.now;
  misses_ = 0;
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
  // Longer Snakes could get stuck in a corner.
  static_assert(LENGTH >= 2 && LENGTH <= 3, "The Snake has 2 or 3 Keys");

  uint8_t free[DIRECTIONS];
  uint8_t freeCount = 0;
  for (uint8_t direction = 0; direction < DIRECTIONS; direction++) {
    // Never back, which is always occupied by the Body.
    const uint8_t key = neighbor(keys_[0], direction);
    if (key != OUTSIDE && !occupies(key)) free[freeCount++] = key;
  }

  const uint8_t next = free[random.below(freeCount)];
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
  Color around = OFF;
  Color body = BODY_COLOR;
  if (flash_ == Flash::MISS) around = MISS_COLOR;
  if (flash_ == Flash::RESET) around = body = RESET_COLOR;
  for (Color &key : frame.keys) key = around;
  for (uint8_t i = 1; i < LENGTH; i++) frame.keys[keys_[i]] = body;
  frame.keys[keys_[0]] = HEAD_COLOR;
}
