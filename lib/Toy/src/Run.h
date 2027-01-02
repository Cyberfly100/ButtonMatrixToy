#pragma once

#include "Mode.h"
#include "PhaseClock.h"

// Whether the Run of a Mode goes on, and everything that follows its end: the
// score is reported, the Mistake or the celebration plays, and then the score
// screen stays until the Mode starts the next Run.
class Run {
 public:
  // Ends what is left of the one before.
  void start(uint32_t now) { clock_.begin(Phase::PLAYING, now); }

  // Either ends the Run with its final score, at a time that may have passed
  // already. Only while it goes on.
  // After a Mistake, the correct Key blinks in the given color.
  void endWithMistake(uint32_t endedAt, uint8_t score, uint8_t correct,
                      const Color &color, ModeContext &context);
  // The celebration spreads from `center`.
  void complete(uint32_t endedAt, uint8_t score, uint8_t center,
                ModeContext &context);

  bool isOver() const { return clock_.phase() != Phase::PLAYING; }
  // Whether the score screen is up, so that a press starts the next Run. Puts it
  // up if it is due.
  bool awaitsNext(uint32_t now);

  // Only once it is over. Draws over the whole frame except for the
  // celebration, which leaves other Keys as they are.
  void drawEnd(ModeContext &context);

 private:
  enum class Phase : uint8_t { PLAYING, MISTAKE, CELEBRATION, SCORE_SCREEN };

  void end(Phase phase, uint32_t endedAt, uint8_t score, uint8_t key,
           ModeContext &context);
  // Of the Mistake or the celebration.
  uint32_t duration() const;

  PhaseClock<Phase> clock_;
  uint8_t score_ = 0;
  uint8_t key_ = 0;  // the correct one, or the center of the celebration
  Color color_ = {0, 0, 0};  // of the correct one
};
