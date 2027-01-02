#pragma once

#include "Mode.h"
#include "Picture.h"

// The player colors the Keys as they like. The Picture is not part of this, as
// it stays while other Modes are played.
class Paint : public Mode {
 public:
  // If the Picture is empty at the start, the colors light up one after another
  // on the first Keys, and go dark together.
  static const uint32_t COLOR_STEP_MS = 100;    // from one color to the next
  static const uint32_t SHOW_COLORS_MS = 1000;  // from the start until dark

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;
  void menuOpening(ModeContext &context) override;

 private:
  void draw(ModeContext &context) const;
  void drawColors(Frame &frame, uint32_t elapsed) const;

  uint8_t brush_ = Picture::DARK;  // the number of its color
  // What each Key showed before its latest press, or when Paint started if it
  // was not pressed since.
  Picture beforePress_ = {};

  bool showsColors_ = false;  // instead of the empty Picture
  uint32_t startedAt_ = 0;
};
