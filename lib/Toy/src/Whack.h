#pragma once

#include "Mode.h"
#include "PhaseClock.h"
#include "RunEnd.h"

// Moles and Traps light up on random Keys. The player presses the Moles before
// they go dark, and leaves the Traps alone. Later on, some Moles turn into
// Traps while they are lit.
class Whack : public Mode {
 public:
  static const uint8_t MOLES = 160;  // to hit in a complete Run
  static const uint8_t MOLES_PER_POINT = 5;

  static const uint32_t OPENING_PAUSE_MS = 1000;
  // Both shrink by the same percentage with every hit, from the first value
  // without any to the last one before the final hit.
  static const uint32_t FIRST_INTERVAL_MS = 600;  // between new Keys
  static const uint32_t LAST_INTERVAL_MS = 115;
  // Each interval is longer or shorter by up to this share. In a steady rhythm,
  // new Keys would seem to be caused by the presses.
  static constexpr float INTERVAL_VARIATION = 0.4f;
  static const uint32_t FIRST_LIT_MS = 1300;
  static const uint32_t LAST_LIT_MS = 650;
  // What a Key has dimmed to when it goes dark.
  static constexpr float DIMMEST_LEVEL = 0.2f;

  // From then on, the chance that a new Key is a Trap rises evenly with every
  // hit, up to this share before the final one.
  static const uint8_t HITS_WITHOUT_TRAPS = 10;
  static constexpr float HIGHEST_TRAP_SHARE = 0.5f;

  // From then on, the chance that a new Mole will turn into a Trap rises in the
  // same way.
  static const uint8_t HITS_WITHOUT_TURNS = 40;
  static constexpr float HIGHEST_TURN_SHARE = 0.2f;
  // When it does, as a share of the time it stays lit.
  static constexpr float EARLIEST_TURN = 0.35f;
  static constexpr float LATEST_TURN = 0.65f;
  // How long it can still be hit then, as the finger may be on its way.
  static const uint32_t TURN_GRACE_MS = 200;

  // How long a Key has to be dark before it can light up again.
  static const uint32_t REST_MS = 500;
  static const uint8_t MAXIMUM_LIT = 9;  // Keys at once

  static const uint32_t HIT_FLASH_MS = 150;
  // How long a Mole that went dark can still be hit.
  static const uint32_t GRACE_MS = 100;

  static const uint8_t ESCAPES = 3;  // that end the Run
  // Of the dark Keys after an Escape. Dimmer than a Trap ever gets.
  static const uint8_t GLOW_BRIGHTNESS = 20;  // of 255
  static const uint32_t FIRST_GLOW_MS = 150;
  static const uint32_t SECOND_GLOW_MS = 300;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;
  uint8_t highestPossibleScore() const override {
    return MOLES / MOLES_PER_POINT;
  }

 private:
  static const uint8_t NO_KEY = KEY_COUNT;

  enum class Phase : uint8_t { PLAY, CELEBRATION, MISTAKE, WAITING };

  enum class State : uint8_t {
    DARK,
    MOLE,
    LATE_MOLE,    // went dark, but can still be hit
    TURNED_MOLE,  // looks like a Trap, but can still be hit
    TRAP,
    HIT,          // flashes at first, and is dark then
  };
  static bool isLit(State state) {
    return state == State::MOLE || state == State::TURNED_MOLE ||
           state == State::TRAP;
  }
  struct KeyState {
    State state;
    uint16_t litMs;    // how long it stays lit, if it is
    uint16_t turnsMs;  // how long it is a Mole before it turns, or 0
    uint32_t since;    // when it lit up, was hit or went dark
  };

  void startRun(ModeContext &context);
  // Handles everything that was due until now, in that order and as of then, so
  // that it does not matter how often the Mode is updated.
  void catchUp(ModeContext &context);
  // Handles what was due first, and returns whether there was anything.
  bool handleNextEvent(ModeContext &context);
  bool handleNextPlayEvent(ModeContext &context);
  void endState(uint8_t key, ModeContext &context);
  // How long after `since` a Key's state ends, or 0 if nothing will end it.
  uint32_t durationOf(const KeyState &key) const;
  void escape(uint8_t key, uint32_t now, ModeContext &context);
  uint8_t score() const { return hits_ / MOLES_PER_POINT; }
  // Ends the Run because of this Key.
  void endRun(Phase phase, uint8_t key, uint32_t now, ModeContext &context);
  // Random, around the one after the hits so far.
  uint32_t nextInterval(RandomSource &random) const;
  // Random. The chance rises evenly with the hits, from none after hitsWithout
  // of them to the highest share before the final hit.
  bool happens(uint8_t hitsWithout, float highestShare,
               RandomSource &random) const;
  void lightUpKey(uint32_t now, RandomSource &random);
  void hit(uint8_t key, ModeContext &context);
  // A time after the hits so far, on its way from the first to the last value.
  uint32_t atCurrentPace(uint32_t firstMs, uint32_t lastMs) const;
  bool glows(uint32_t now) const;
  void draw(ModeContext &context) const;
  void drawKeys(ModeContext &context) const;
  Color colorOf(const KeyState &key, uint32_t now) const;

  PhaseClock<Phase> clock_;

  KeyState keys_[KEY_COUNT] = {};
  uint8_t hits_ = 0;  // in this Run
  // When a Key last lit up, and how long after that the next one does.
  uint32_t litUpAt_ = 0;
  uint32_t intervalMs_ = 0;

  uint8_t escapes_ = 0;  // in this Run
  uint32_t escapedAt_ = 0;

  uint8_t lastKey_ = 0;  // the one that ended the Run
};
