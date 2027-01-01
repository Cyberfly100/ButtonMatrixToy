#pragma once

#include <stdint.h>

// The Best Score of the current Mode, as the Mode gets to see it.
class BestScore {
 public:
  explicit BestScore(uint8_t value) : value_(value) {}

  // 0 if there is none yet.
  uint8_t value() const { return value_; }

  // Whether the latest finished Run set it.
  bool isNew() const { return isNew_; }

  // To be called as soon as the score of a Run is final.
  void report(uint8_t score) {
    isNew_ = score > value_;
    if (isNew_) value_ = score;
  }

 private:
  uint8_t value_;
  bool isNew_ = false;
};
