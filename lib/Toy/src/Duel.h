#pragma once

#include "Mode.h"
#include "PhaseClock.h"

// Two players, each with one half of the grid, compete to react first.
class Duel : public Mode {
 public:
  static const uint8_t WINNING_POINTS = 5;

  // How long both halves stay lit before the first Bout.
  static const uint32_t READY_MS = 1000;

  // From the start of a Bout to the Signal.
  static const uint32_t SHORTEST_WAIT_MS = 2000;
  static const uint32_t SHORTEST_WAIT_WITH_FAKES_MS = 3000;
  static const uint32_t LONGEST_WAIT_MS = 8000;

  // The shares of the Bouts with one and with two Fakes. The rest has none.
  static constexpr float ONE_FAKE_SHARE = 0.25f;
  static constexpr float TWO_FAKES_SHARE = 0.25f;
  static const uint32_t FAKE_MS = 300;
  // The least darkness before and after each Fake.
  static const uint32_t FAKE_GAP_MS = 500;

  // If nobody presses for so long after the Signal, the players take a break.
  static const uint32_t SIGNAL_MS = 3000;

  // After the first press of a Bout, one of the other player makes it a tie
  // until this much later. The button board checks all Keys every 10 ms and
  // reports what it finds by the order of their numbers, not by time. So two
  // presses from the same check, which arrive well within this time, do not say
  // who was first. Those from the next check normally arrive after it.
  static const uint32_t TIE_MS = 5;

  static const uint32_t RESULT_MS = 500;
  static const uint32_t POINTS_MS = 1500;  // shown after every result

  // Of a half whose player is not ready yet, from 0 to 1.
  static constexpr float GLOW_LEVEL = 0.12f;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  enum class Phase : uint8_t {
    GETTING_READY,
    BOTH_READY,
    BEFORE_SIGNAL,
    SIGNAL,
    DECISION,  // after the first press, as it may still become a tie
    RESULT,
    POINTS,
    CELEBRATION,
    WAITING,  // for a new Contest
  };

  // Each has the two columns on their side.
  enum Player : uint8_t { LEFT, RIGHT };
  static const uint8_t PLAYERS = 2;
  static Player playerOf(uint8_t key) {
    return key % KEYS_PER_SIDE < KEYS_PER_SIDE / 2 ? LEFT : RIGHT;
  }

  static Player otherThan(Player player) {
    return player == LEFT ? RIGHT : LEFT;
  }

  static const uint8_t MOST_FAKES = 2;  // in one Bout
  struct Fake {
    uint16_t from;       // milliseconds since the start of the Bout
    uint8_t colorIndex;  // in the list of colors
  };

  void startContest(uint32_t now);
  // Waits until both players are ready. The points are kept.
  void getReady(uint32_t now);
  // Starts the next Bout if the phase has lasted for so long, and returns
  // whether it has.
  bool startBoutAfter(uint32_t durationMs, ModeContext &context);
  // Draws by lot how long the next Bout's wait is, and its Fakes.
  void planBout(RandomSource &random);
  // Of the whole grid, this long after the start of the Bout.
  Color colorDuringWait(uint32_t elapsed) const;
  void pressFirst(uint8_t key, ModeContext &context);
  // Of the current Bout, unless it is a tie.
  Player winner() const {
    return isFalseStart_ ? otherThan(firstPlayer_) : firstPlayer_;
  }
  bool isContestOver() const {
    return points_[LEFT] == WINNING_POINTS || points_[RIGHT] == WINNING_POINTS;
  }
  // Where the celebration starts.
  uint8_t winningKey() const;
  // Handles everything that was due until now, in that order and as of then, so
  // that it does not matter how often the Mode is updated.
  void catchUp(ModeContext &context);
  // Returns whether there was anything to end.
  bool endPhaseIfOver(ModeContext &context);
  void draw(ModeContext &context) const;
  void drawResult(Frame &frame) const;
  void drawPoints(Frame &frame) const;

  PhaseClock<Phase> clock_;
  bool isReady_[PLAYERS] = {};
  uint8_t points_[PLAYERS] = {};

  uint32_t waitMs_ = 0;  // from the start of the Bout to the Signal
  uint8_t fakeCount_ = 0;
  Fake fakes_[MOST_FAKES] = {};

  // About the first press of the Bout.
  Player firstPlayer_ = LEFT;
  uint8_t firstKey_ = 0;
  bool isFalseStart_ = false;
  bool isTie_ = false;
  Color shownAtPress_ = OFF;  // what the whole grid showed
};
