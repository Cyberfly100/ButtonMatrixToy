#include "Whack.h"

#include <math.h>

#include "Brightness.h"

static const Color MOLE_COLOR = {0, 255, 0};
static const Color TRAP_COLOR = {255, 0, 0};
static const Color GLOW_COLOR = {Whack::GLOW_BRIGHTNESS, 0, 0};
static const Color HIT_COLOR = {RunEnd::BRIGHT_WHITE, RunEnd::BRIGHT_WHITE,
                                RunEnd::BRIGHT_WHITE};

void Whack::start(ModeContext &context) { startRun(context); }

void Whack::startRun(ModeContext &context) {
  static_assert(OPENING_PAUSE_MS >= REST_MS,
                "The first Key would not have been dark for long enough");
  for (KeyState &key : keys_) key = {State::DARK, 0, 0, context.now};
  clock_.begin(Phase::PLAY, context.now);
  hits_ = 0;
  escapes_ = 0;
  litUpAt_ = context.now;
  intervalMs_ = OPENING_PAUSE_MS;
}

void Whack::update(ModeContext &context) {
  catchUp(context);
  draw(context);
}

void Whack::keyPressed(uint8_t key, ModeContext &context) {
  catchUp(context);
  if (clock_.phase() == Phase::PLAY) {
    const State state = keys_[key].state;
    if (state == State::MOLE || state == State::LATE_MOLE ||
        state == State::TURNED_MOLE) {
      hit(key, context);
    } else if (state == State::TRAP) {
      endRun(Phase::MISTAKE, key, context.now, context);
    }
  } else if (clock_.phase() == Phase::WAITING) {
    startRun(context);
  }
  draw(context);
}

void Whack::hit(uint8_t key, ModeContext &context) {
  keys_[key] = {State::HIT, 0, 0, context.now};
  hits_++;
  if (hits_ == MOLES) endRun(Phase::CELEBRATION, key, context.now, context);
}

void Whack::escape(uint8_t key, uint32_t now, ModeContext &context) {
  escapes_++;
  escapedAt_ = now;
  if (escapes_ == ESCAPES) endRun(Phase::MISTAKE, key, now, context);
}

void Whack::endRun(Phase phase, uint8_t key, uint32_t now,
                   ModeContext &context) {
  clock_.begin(phase, now);
  lastKey_ = key;
  context.bestScore.report(score(), now,
                           phase == Phase::CELEBRATION ? RunEnd::CELEBRATION_MS
                                                       : RunEnd::MISTAKE_MS);
}

void Whack::catchUp(ModeContext &context) {
  while (handleNextEvent(context)) {
  }
}

bool Whack::handleNextEvent(ModeContext &context) {
  // Without a default, so that the compiler warns about a missing phase.
  switch (clock_.phase()) {
    case Phase::PLAY:
      return handleNextPlayEvent(context);
    case Phase::CELEBRATION:
      return clock_.moveOnAfter(RunEnd::CELEBRATION_MS, Phase::WAITING,
                                context.now);
    case Phase::MISTAKE:
      return clock_.moveOnAfter(RunEnd::MISTAKE_MS, Phase::WAITING,
                                context.now);
    case Phase::WAITING:
      return false;  // only ends by a Key press
  }
  return false;
}

bool Whack::handleNextPlayEvent(ModeContext &context) {
  uint8_t next = NO_KEY;
  uint32_t overdue = 0;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const uint32_t duration = durationOf(keys_[key]);
    const uint32_t elapsed = context.now - keys_[key].since;
    if (duration == 0 || elapsed < duration) continue;
    if (next != NO_KEY && elapsed - duration <= overdue) continue;
    next = key;
    overdue = elapsed - duration;
  }
  const uint32_t sinceLitUp = context.now - litUpAt_;
  const bool isNewKeyDue = sinceLitUp >= intervalMs_;
  // At the same moment, a Key goes dark before another lights up.
  if (next != NO_KEY && (!isNewKeyDue || overdue >= sinceLitUp - intervalMs_)) {
    endState(next, context);
    return true;
  }
  if (!isNewKeyDue) return false;
  litUpAt_ += intervalMs_;
  intervalMs_ = nextInterval(context.random);
  lightUpKey(litUpAt_, context.random);
  return true;
}

uint32_t Whack::durationOf(const KeyState &key) const {
  // Without a default, so that the compiler warns about a missing state.
  switch (key.state) {
    case State::MOLE:
      return key.turnsMs > 0 ? key.turnsMs : key.litMs;
    case State::TURNED_MOLE:
      return key.turnsMs + TURN_GRACE_MS;
    case State::TRAP:
      return key.litMs;
    case State::LATE_MOLE:
      return GRACE_MS;
    case State::DARK:
    case State::HIT:
      return 0;
  }
  return 0;
}

void Whack::endState(uint8_t index, ModeContext &context) {
  KeyState &key = keys_[index];
  const uint32_t endedAt = key.since + durationOf(key);
  if (key.state == State::MOLE && key.turnsMs > 0) {
    key.state = State::TURNED_MOLE;  // and dims on as before
  } else if (key.state == State::TURNED_MOLE) {
    key.state = State::TRAP;
  } else if (key.state == State::MOLE) {
    key = {State::LATE_MOLE, 0, 0, endedAt};
  } else if (key.state == State::TRAP) {
    key = {State::DARK, 0, 0, endedAt};
  } else {
    key.state = State::DARK;  // since it was a late Mole
    escape(index, endedAt, context);
  }
}

uint32_t Whack::nextInterval(RandomSource &random) const {
  const float position = random.below(65536) / 32768.0f - 1;  // from -1 to 1
  return lroundf(atCurrentPace(FIRST_INTERVAL_MS, LAST_INTERVAL_MS) *
                 (1 + INTERVAL_VARIATION * position));
}

bool Whack::happens(uint8_t hitsWithout, float highestShare,
                    RandomSource &random) const {
  if (hits_ <= hitsWithout) return false;
  const float progress =
      static_cast<float>(hits_ - hitsWithout) / (MOLES - 1 - hitsWithout);
  return random.below(65536) < highestShare * progress * 65536;
}

void Whack::lightUpKey(uint32_t now, RandomSource &random) {
  uint8_t rested[KEY_COUNT];
  uint8_t restedCount = 0;
  uint8_t litCount = 0;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    if (isLit(keys_[key].state)) {
      litCount++;
    } else if (now - keys_[key].since >= REST_MS) {
      rested[restedCount++] = key;
    }
  }
  if (litCount >= MAXIMUM_LIT || restedCount == 0) return;
  const uint8_t key = rested[random.below(restedCount)];
  const uint16_t litMs = atCurrentPace(FIRST_LIT_MS, LAST_LIT_MS);
  static_assert(LATEST_TURN * LAST_LIT_MS + TURN_GRACE_MS <= LAST_LIT_MS,
                "A Mole that turned would go dark before it is a Trap");
  if (happens(HITS_WITHOUT_TRAPS, HIGHEST_TRAP_SHARE, random)) {
    keys_[key] = {State::TRAP, litMs, 0, now};
    return;
  }
  uint16_t turnsMs = 0;
  if (happens(HITS_WITHOUT_TURNS, HIGHEST_TURN_SHARE, random)) {
    const float position = random.below(65536) / 65536.0f;
    turnsMs = lroundf(
        litMs * (EARLIEST_TURN + (LATEST_TURN - EARLIEST_TURN) * position));
  }
  keys_[key] = {State::MOLE, litMs, turnsMs, now};
}

uint32_t Whack::atCurrentPace(uint32_t firstMs, uint32_t lastMs) const {
  const float ratio = static_cast<float>(lastMs) / firstMs;
  const float progress = static_cast<float>(hits_) / (MOLES - 1);
  return lroundf(firstMs * powf(ratio, progress));
}

bool Whack::glows(uint32_t now) const {
  if (escapes_ == 0) return false;
  return now - escapedAt_ < (escapes_ == 1 ? FIRST_GLOW_MS : SECOND_GLOW_MS);
}

void Whack::draw(ModeContext &context) const {
  static_assert(MOLES / MOLES_PER_POINT <= RunEnd::HIGHEST_SCORE,
                "The score would not fit on the Keys");
  Frame &frame = context.frame;
  const uint32_t elapsed = clock_.elapsed(context.now);
  frame.clear();
  switch (clock_.phase()) {
    case Phase::PLAY:
      drawKeys(context);
      break;
    case Phase::CELEBRATION:
      RunEnd::drawCelebration(frame, elapsed, lastKey_);
      break;
    case Phase::MISTAKE:
      RunEnd::drawMistake(frame, elapsed, lastKey_,
                          keys_[lastKey_].state == State::TRAP ? TRAP_COLOR
                                                               : MOLE_COLOR);
      break;
    case Phase::WAITING:
      RunEnd::drawScoreScreen(context, elapsed, score());
      break;
  }
}

void Whack::drawKeys(ModeContext &context) const {
  const Color dark = glows(context.now) ? GLOW_COLOR : OFF;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const Color color = colorOf(keys_[key], context.now);
    context.frame.keys[key] = color == OFF ? dark : color;
  }
}

Color Whack::colorOf(const KeyState &key, uint32_t now) const {
  const uint32_t elapsed = now - key.since;
  if (key.state == State::HIT && elapsed < HIT_FLASH_MS) return HIT_COLOR;
  if (!isLit(key.state)) return OFF;
  const float progress = static_cast<float>(elapsed) / key.litMs;
  return scaled(key.state == State::MOLE ? MOLE_COLOR : TRAP_COLOR,
                1 - (1 - DIMMEST_LEVEL) * progress);
}
