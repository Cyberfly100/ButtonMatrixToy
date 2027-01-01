#pragma once

#include "Mode.h"
#include "RunEnd.h"

// Every press sends out a Wave, and Waves add up where they meet.
class Ripples : public Mode {
 public:
  // How long the front of a Wave takes from one corner to the opposite one,
  // which sets the speed of all Waves.
  static const uint32_t CROSSING_MS = 1000;
  // From its front to its back, in Keys.
  static constexpr float WIDTH = 1.5f;
  // At the distance of two opposite corners. It is 1 on the pressed Key.
  static constexpr float FAR_STRENGTH = 0.3f;

  // The most light that all Keys give together, as the sum of their channels.
  // The brightest score screen, which is 16 Keys in bright white, has as much.
  static const uint16_t MAXIMUM_LIGHT = KEY_COUNT * 3 * RunEnd::BRIGHT_WHITE;

  // Another press removes the oldest Wave.
  static const uint8_t MAXIMUM_WAVES = 16;

  void start(ModeContext &context) override;
  void update(ModeContext &context) override;
  void keyPressed(uint8_t key, ModeContext &context) override;

 private:
  struct Wave {
    uint32_t sentAt;
    Color color;  // at full strength
    // In Keys, from the pressed one. Kept, as working them out takes a square
    // root each, which is too much to do for every Wave in every frame.
    float distances[KEY_COUNT];
    float farthest;  // of these
  };

  // What a Key would show if its channels had no maximum.
  struct Light {
    float r;
    float g;
    float b;
  };

  void removeFinished(uint32_t now);
  void removeOldest();
  uint8_t chooseColor(RandomSource &random);
  void addLight(const Wave &wave, uint32_t now,
                Light (&lights)[KEY_COUNT]) const;
  void draw(ModeContext &context) const;

  Wave waves_[MAXIMUM_WAVES] = {};  // those under way first, oldest to newest
  uint8_t count_ = 0;               // how many are under way
  // Of the latest Wave, also if it is over, as a position on the rainbow.
  uint8_t latestColor_ = 0;
  bool hasLatestColor_ = false;  // not before the first Wave
};
