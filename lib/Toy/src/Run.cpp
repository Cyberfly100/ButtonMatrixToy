#include "Run.h"

#include "RunEnd.h"

void Run::endWithMistake(uint32_t endedAt, uint8_t score, uint8_t correct,
                         const Color &color, ModeContext &context) {
  color_ = color;
  end(Phase::MISTAKE, endedAt, score, correct, context);
}

void Run::complete(uint32_t endedAt, uint8_t score, uint8_t center,
                   ModeContext &context) {
  end(Phase::CELEBRATION, endedAt, score, center, context);
}

void Run::end(Phase phase, uint32_t endedAt, uint8_t score, uint8_t key,
              ModeContext &context) {
  clock_.begin(phase, endedAt);
  score_ = score;
  key_ = key;
  context.bestScore.report(score, endedAt, duration());
}

uint32_t Run::duration() const {
  return clock_.phase() == Phase::MISTAKE ? RunEnd::MISTAKE_MS
                                          : RunEnd::CELEBRATION_MS;
}

bool Run::awaitsNext(uint32_t now) {
  if (clock_.phase() == Phase::SCORE_SCREEN) return true;
  return isOver() && clock_.moveOnAfter(duration(), Phase::SCORE_SCREEN, now);
}

void Run::drawEnd(ModeContext &context) {
  const bool isScoreDue = awaitsNext(context.now);
  const uint32_t elapsed = clock_.elapsed(context.now);
  if (isScoreDue) {
    RunEnd::drawScoreScreen(context, elapsed, score_);
  } else if (clock_.phase() == Phase::MISTAKE) {
    RunEnd::drawMistake(context.frame, elapsed, key_, color_);
  } else {
    RunEnd::drawCelebration(context.frame, elapsed, key_);
  }
}
