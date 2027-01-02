#pragma once

#include <stdint.h>

#include "Duel.h"
#include "Fade.h"
#include "Flood.h"
#include "LightsOut.h"
#include "Memory.h"
#include "Mode.h"
#include "Paint.h"
#include "Pairs.h"
#include "Ripples.h"
#include "Settings.h"
#include "Simon.h"
#include "Snake.h"
#include "Spot.h"
#include "Toy.h"
#include "Whack.h"

// The ordered list of Modes, each with its name for display. To add one, include
// its header and add it at the end, so that the others keep their numbers.
#define MODE_LIST(ENTRY)         \
  ENTRY(Fade, "Fade")            \
  ENTRY(Snake, "Snake")          \
  ENTRY(Simon, "Simon")          \
  ENTRY(Spot, "Spot")            \
  ENTRY(Pairs, "Pairs")          \
  ENTRY(Memory, "Memory")        \
  ENTRY(LightsOut, "Lights Out") \
  ENTRY(Ripples, "Ripples")      \
  ENTRY(Whack, "Whack")          \
  ENTRY(Duel, "Duel")            \
  ENTRY(Flood, "Flood")          \
  ENTRY(Paint, "Paint")

// One toy's own instances of all Modes in the list. Must outlive the Toy.
class ModeList {
 public:
#define COUNT_ENTRY(ModeClass, modeName) +1
  static const uint8_t COUNT = MODE_LIST(COUNT_ENTRY);
#undef COUNT_ENTRY
  static_assert(COUNT <= Toy::MODE_LIMIT, "The Menu has no more Keys for Modes");
  static_assert(COUNT <= Settings::BEST_SCORES,
                "Each Mode needs a place for its Best Score");

  ModeList() = default;
  ModeList(const ModeList &) = delete;  // as it points to its own Modes
  ModeList &operator=(const ModeList &) = delete;

  // In order, as the Toy takes them.
  Mode *const *modes() const { return modes_; }

  // Of the Mode with this number, which must be from 1 to COUNT.
  static const char *name(uint8_t number) {
#define NAME_ENTRY(ModeClass, modeName) modeName,
    static const char *const NAMES[] = {MODE_LIST(NAME_ENTRY)};
#undef NAME_ENTRY
    return NAMES[number - 1];
  }

 private:
#define INSTANCE_ENTRY(ModeClass, modeName) ModeClass instanceOf##ModeClass##_;
  MODE_LIST(INSTANCE_ENTRY)
#undef INSTANCE_ENTRY

#define POINTER_ENTRY(ModeClass, modeName) &instanceOf##ModeClass##_,
  Mode *const modes_[COUNT] = {MODE_LIST(POINTER_ENTRY)};
#undef POINTER_ENTRY
};

#undef MODE_LIST
