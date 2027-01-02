#include "Duel.h"

#include "Brightness.h"
#include "RunEnd.h"

// Both halves together draw no more than the whole grid in bright white, and
// neither do the Fakes.
static const Color PLAYER_COLORS[] = {{0, 0, 255}, {255, 200, 0}};
static const Color FALSE_START_COLOR = {255, 0, 0};
static const Color SIGNAL_COLOR = {0, 255, 0};
static const Color WHITE = {RunEnd::BRIGHT_WHITE, RunEnd::BRIGHT_WHITE,
                            RunEnd::BRIGHT_WHITE};
// Red, violet and white.
static const Color FAKE_COLORS[] = {{255, 0, 0}, {150, 0, 210}, WHITE};
static const uint8_t FAKE_COLOR_COUNT =
    sizeof(FAKE_COLORS) / sizeof(FAKE_COLORS[0]);

// In the middle of each half's outer edge.
static const uint8_t MIDDLE_KEYS[] = {4, 7};

static void fill(Frame &frame, const Color &color) {
  for (Color &key : frame.keys) key = color;
}

void Duel::start(ModeContext &context) { startContest(context.now); }

void Duel::startContest(uint32_t now) {
  for (uint8_t &points : points_) points = 0;
  getReady(now);
}

void Duel::getReady(uint32_t now) {
  clock_.begin(Phase::GETTING_READY, now);
  for (bool &isReady : isReady_) isReady = false;
}

void Duel::update(ModeContext &context) {
  catchUp(context);
  draw(context);
}

void Duel::keyPressed(uint8_t key, ModeContext &context) {
  catchUp(context);
  switch (clock_.phase()) {
    case Phase::GETTING_READY:
      isReady_[playerOf(key)] = true;
      if (isReady_[LEFT] && isReady_[RIGHT]) {
        clock_.begin(Phase::BOTH_READY, context.now);
      }
      break;
    case Phase::WAIT:
    case Phase::SIGNAL:
      pressFirst(key, context);
      break;
    case Phase::DECISION:
      if (playerOf(key) == firstPlayer_) break;
      isTie_ = true;
      clock_.begin(Phase::RESULT, context.now);
      break;
    case Phase::WAITING:
      startContest(context.now);
      break;
    case Phase::BOTH_READY:
    case Phase::RESULT:
    case Phase::POINTS:
    case Phase::CELEBRATION:
      break;  // ignored
  }
  draw(context);
}

void Duel::pressFirst(uint8_t key, ModeContext &context) {
  firstPlayer_ = playerOf(key);
  firstKey_ = key;
  isFalseStart_ = clock_.phase() == Phase::WAIT;
  isTie_ = false;
  shownAtPress_ = isFalseStart_ ? colorDuringWait(clock_.elapsed(context.now))
                                : SIGNAL_COLOR;
  clock_.begin(Phase::DECISION, context.now);
}

uint8_t Duel::winningKey() const {
  return isFalseStart_ ? MIDDLE_KEYS[winner()] : firstKey_;
}

void Duel::planBout(RandomSource &random) {
  static_assert(SHORTEST_WAIT_WITH_FAKES_MS >=
                    MOST_FAKES * FAKE_MS + (MOST_FAKES + 1) * FAKE_GAP_MS,
                "The Fakes would not fit into the shortest wait");
  const float lot = random.below(65536) / 65536.0f;
  fakeCount_ = lot < TWO_FAKES_SHARE                    ? 2
               : lot < TWO_FAKES_SHARE + ONE_FAKE_SHARE ? 1
                                                        : 0;
  const uint32_t shortest =
      fakeCount_ > 0 ? SHORTEST_WAIT_WITH_FAKES_MS : SHORTEST_WAIT_MS;
  waitMs_ = shortest + random.below(LONGEST_WAIT_MS - shortest + 1);
  if (fakeCount_ == 0) return;

  // The darkness beyond the gaps is split at random places.
  const uint32_t spare =
      waitMs_ - fakeCount_ * FAKE_MS - (fakeCount_ + 1) * FAKE_GAP_MS;
  uint16_t places[MOST_FAKES] = {};
  for (uint8_t i = 0; i < fakeCount_; i++) places[i] = random.below(spare + 1);
  if (fakeCount_ == 2 && places[0] > places[1]) {
    const uint16_t later = places[0];
    places[0] = places[1];
    places[1] = later;
  }
  for (uint8_t i = 0; i < fakeCount_; i++) {
    fakes_[i].from = FAKE_GAP_MS + i * (FAKE_MS + FAKE_GAP_MS) + places[i];
    fakes_[i].color = random.below(FAKE_COLOR_COUNT);
  }
}

Color Duel::colorDuringWait(uint32_t elapsed) const {
  for (uint8_t i = 0; i < fakeCount_; i++) {
    const Fake &fake = fakes_[i];
    if (elapsed >= fake.from && elapsed < fake.from + FAKE_MS) {
      return FAKE_COLORS[fake.color];
    }
  }
  return OFF;
}

void Duel::catchUp(ModeContext &context) {
  while (endPhaseIfOver(context)) {
  }
}

bool Duel::endPhaseIfOver(ModeContext &context) {
  // Without a default, so that the compiler warns about a missing phase.
  switch (clock_.phase()) {
    case Phase::BOTH_READY:
      if (!clock_.moveOnAfter(READY_MS, Phase::WAIT, context.now)) return false;
      planBout(context.random);
      return true;
    case Phase::WAIT:
      return clock_.moveOnAfter(waitMs_, Phase::SIGNAL, context.now);
    case Phase::SIGNAL:
      if (clock_.elapsed(context.now) < SIGNAL_MS) return false;
      getReady(context.now);
      return true;
    case Phase::DECISION:
      if (!clock_.moveOnAfter(TIE_MS, Phase::RESULT, context.now)) return false;
      points_[winner()]++;
      return true;
    case Phase::RESULT:
      return clock_.moveOnAfter(
          RESULT_MS, isContestOver() ? Phase::CELEBRATION : Phase::POINTS,
          context.now);
    case Phase::POINTS:
      if (!clock_.moveOnAfter(POINTS_MS, Phase::WAIT, context.now)) {
        return false;
      }
      planBout(context.random);
      return true;
    case Phase::CELEBRATION:
      return clock_.moveOnAfter(RunEnd::CELEBRATION_MS, Phase::WAITING,
                                context.now);
    case Phase::GETTING_READY:
    case Phase::WAITING:
      return false;  // only end by a Key press
  }
  return false;
}

void Duel::draw(ModeContext &context) const {
  static_assert(WINNING_POINTS <= KEY_COUNT / PLAYERS,
                "The points would not fit on a half");
  Frame &frame = context.frame;
  frame.clear();
  switch (clock_.phase()) {
    case Phase::GETTING_READY:
    case Phase::BOTH_READY:
      for (uint8_t key = 0; key < KEY_COUNT; key++) {
        const Player player = playerOf(key);
        frame.keys[key] =
            scaled(PLAYER_COLORS[player], isReady_[player] ? 1 : GLOW_LEVEL);
      }
      drawPoints(frame);
      break;
    case Phase::WAIT:
      fill(frame, colorDuringWait(clock_.elapsed(context.now)));
      break;
    case Phase::SIGNAL:
      fill(frame, SIGNAL_COLOR);
      break;
    case Phase::DECISION:
      // Neither a Fake nor the Signal may come or go once somebody has pressed.
      fill(frame, shownAtPress_);
      break;
    case Phase::RESULT:
      drawResult(frame);
      break;
    case Phase::CELEBRATION:
      RunEnd::drawCelebration(frame, clock_.elapsed(context.now), winningKey());
      break;
    case Phase::POINTS:
    case Phase::WAITING:
      drawPoints(frame);
      break;
  }
}

void Duel::drawResult(Frame &frame) const {
  if (isTie_) {
    fill(frame, WHITE);
    return;
  }
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const Player player = playerOf(key);
    if (player == winner()) {
      frame.keys[key] = PLAYER_COLORS[player];
    } else if (isFalseStart_) {
      frame.keys[key] = FALSE_START_COLOR;
    }
  }
}

void Duel::drawPoints(Frame &frame) const {
  static const uint8_t COLUMNS = KEYS_PER_SIDE / 2;  // of each player
  for (uint8_t i = 0; i < points_[LEFT]; i++) {
    const uint8_t key = i / COLUMNS * KEYS_PER_SIDE + i % COLUMNS;
    frame.keys[key] = PLAYER_COLORS[LEFT];
  }
  for (uint8_t i = 0; i < points_[RIGHT]; i++) {
    const uint8_t rowEnd = (i / COLUMNS + 1) * KEYS_PER_SIDE - 1;
    frame.keys[rowEnd - i % COLUMNS] = PLAYER_COLORS[RIGHT];
  }
}
