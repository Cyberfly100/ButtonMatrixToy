#include "Snake.h"

#include "Rainbow.h"
#include "Ripple.h"
#include "Speed.h"

static const Color HEAD_COLOR = {255, 0, 0};
static const Color BODY_COLOR = {0, 255, 0};
static const Color MISS_COLOR = {Snake::MISS_FLASH_BRIGHTNESS,
                                 Snake::MISS_FLASH_BRIGHTNESS,
                                 Snake::MISS_FLASH_BRIGHTNESS};
static const Color RESET_COLOR = {Snake::RESET_FLASH_BRIGHTNESS, 0, 0};

// How many Keys wide the ring of the ripple is.
static const float RIPPLE_WIDTH = 2.5f;

// Directions are numbered clockwise: up, right, down, left.
static const uint8_t DIRECTIONS = 4;
static const uint8_t BACK = 2;

// The ring of the ripple holds one whole rainbow.
static Color rippleColor(float behind) {
  return rainbow(static_cast<uint8_t>(behind * 255));
}

// The next Key in a direction, re-entering at the opposite edge.
static uint8_t neighbor(uint8_t key, uint8_t direction) {
  static const uint8_t ROW_STEP[DIRECTIONS] = {KEYS_PER_SIDE - 1, 0, 1, 0};
  static const uint8_t COLUMN_STEP[DIRECTIONS] = {0, 1, 0, KEYS_PER_SIDE - 1};
  const uint8_t row =
      (key / KEYS_PER_SIDE + ROW_STEP[direction]) % KEYS_PER_SIDE;
  const uint8_t column =
      (key % KEYS_PER_SIDE + COLUMN_STEP[direction]) % KEYS_PER_SIDE;
  return row * KEYS_PER_SIDE + column;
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
  stepMs_ = shortenedStep(stepMs_, SPEED_UP_PERCENT, MINIMUM_STEP_MS);
}

void Snake::drawRipple(ModeContext &context) const {
  const float progress =
      static_cast<float>(context.now - caughtAt_) / RIPPLE_MS;
  context.frame.clear();
  drawRing(context.frame, caughtKey_, progress, RIPPLE_WIDTH, rippleColor);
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
  Color around = OFF;
  Color body = BODY_COLOR;
  if (flash_ == Flash::MISS) around = MISS_COLOR;
  if (flash_ == Flash::RESET) around = body = RESET_COLOR;
  for (Color &key : frame.keys) key = around;
  for (uint8_t i = 1; i < LENGTH; i++) frame.keys[keys_[i]] = body;
  frame.keys[keys_[0]] = HEAD_COLOR;
}
