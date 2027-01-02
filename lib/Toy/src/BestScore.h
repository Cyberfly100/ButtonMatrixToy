#pragma once

#include <stdint.h>

// The Best Score of the current Mode, as the Mode gets to see it.
class BestScore {
 public:
  // `value` is where it is kept, and must outlive this.
  explicit BestScore(uint8_t &value) : value_(&value) {}

  // 0 if there is none yet.
  uint8_t value() const { return *value_; }

  // Whether the latest finished Run set it.
  bool isNew() const { return isNew_; }

  // To be called as soon as the score of a Run is final, with how long it takes
  // from now until the score screen is due.
  void report(uint8_t score, uint32_t now, uint32_t untilScreenMs) {
    isNew_ = score > *value_;
    if (isNew_) *value_ = score;
    reportedAt_ = now;
    untilScreenMs_ = untilScreenMs;
  }

  // Whether the score screen of the latest finished Run is or was due. Only
  // right if there was such a Run.
  bool isScreenDue(uint32_t now) const {
    return now - reportedAt_ >= untilScreenMs_;
  }

 private:
  uint8_t *value_;
  bool isNew_ = false;
  uint32_t reportedAt_ = 0;
  uint32_t untilScreenMs_ = 0;
};
