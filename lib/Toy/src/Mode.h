#pragma once

#include <stdint.h>

#include "BestScore.h"
#include "Frame.h"
#include "Picture.h"
#include "PictureChange.h"
#include "RandomSource.h"
#include "Sleep.h"

// What a Mode is given on every call. The frame keeps its contents between
// calls, so a Mode only needs to draw what changes.
struct ModeContext {
  // Milliseconds. Wraps around, so only compare differences. Stands still
  // during Sleep.
  uint32_t now;
  Frame &frame;
  RandomSource &random;
  BestScore &bestScore;  // of this Mode, if it keeps a score
  Picture &picture;      // for Paint, which changes it. The Toy keeps it
  PictureChange &pictureChange;  // has to be told of every change
};

// One of the self-contained programs the toy can run. Nothing here may block.
class Mode {
 public:
  // Must fully reset the Mode: it can be started again at any moment. The
  // frame is already dark.
  virtual void start(ModeContext &context) = 0;

  virtual void update(ModeContext &context) = 0;

  virtual void keyPressed(uint8_t key, ModeContext &context) = 0;

  // Only comes for Keys whose press the Mode was told of since its start. Also
  // comes during Sleep, in which time stands still.
  virtual void keyReleased(uint8_t /* key */, ModeContext &) {}

  // The Menu is about to be shown, as all corners are down. Comes after the
  // press of the last one. The Mode does not go on, but may be started again.
  virtual void menuOpening(ModeContext &) {}

  // How long after the last press the toy goes to Sleep, in milliseconds. Also
  // applies to the Menu if it was opened from this Mode.
  virtual uint32_t sleepWait() const { return Sleep::WAIT_MS; }

  // 0 if the Mode keeps no score. Otherwise it has to report each finished Run
  // to the Best Score.
  virtual uint8_t highestPossibleScore() const { return 0; }

 protected:
  ~Mode() = default;  // Modes are never deleted through this interface
};
