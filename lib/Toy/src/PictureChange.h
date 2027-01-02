#pragma once

#include <stdint.h>

// The latest change of the Picture that the Toy has not dealt with yet.
class PictureChange {
 public:
  // To be called with each change, and with when it was due. That is earlier
  // than now if no update came in time.
  void report(uint32_t at) {
    isPending_ = true;
    at_ = at;
  }

  bool isPending() const { return isPending_; }
  // Whether it is pending and at least this long ago.
  bool isOlderThan(uint32_t duration, uint32_t now) const {
    return isPending_ && now - at_ >= duration;
  }
  void settle() { isPending_ = false; }

 private:
  bool isPending_ = false;
  uint32_t at_ = 0;
};
