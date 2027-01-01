#include "Ripples.h"

#include "DifferentColor.h"
#include "Rainbow.h"
#include "Ripple.h"

// Between two opposite corners, in Keys: three times the square root of 2.
static constexpr float CROSSING = 4.2426407f;

// How far a Wave's front has come after this many milliseconds, in Keys.
static float frontAfter(uint32_t elapsed) {
  return elapsed * (CROSSING / Ripples::CROSSING_MS);
}

// How much of a Wave is left at a distance from the pressed Key.
static float strengthAt(float distance) {
  return 1 - distance * ((1 - Ripples::FAR_STRENGTH) / CROSSING);
}

// How bright a Wave is from 0 at its front to 1 at its back. It starts and ends
// without a bend, and takes no exponential or sine.
static float tailLevel(float behind) {
  return 1 - behind * behind * (3 - 2 * behind);
}

void Ripples::start(ModeContext &) {
  count_ = 0;
  hasLatestColor_ = false;
}

void Ripples::update(ModeContext &context) {
  removeFinished(context.now);
  draw(context);
}

void Ripples::keyPressed(uint8_t key, ModeContext &context) {
  removeFinished(context.now);
  if (count_ == MAXIMUM_WAVES) removeOldest();
  Wave &wave = waves_[count_++];
  wave.sentAt = context.now;
  wave.color = rainbow(chooseColor(context.random));
  for (uint8_t other = 0; other < KEY_COUNT; other++) {
    wave.distances[other] = distance(key, other);
  }
  wave.farthest = farthestDistance(key);
  draw(context);
}

void Ripples::removeFinished(uint32_t now) {
  uint8_t kept = 0;
  for (uint8_t i = 0; i < count_; i++) {
    const Wave &wave = waves_[i];
    if (frontAfter(now - wave.sentAt) >= wave.farthest + WIDTH) continue;
    if (kept != i) waves_[kept] = wave;
    kept++;
  }
  count_ = kept;
}

void Ripples::removeOldest() {
  count_--;
  for (uint8_t i = 0; i < count_; i++) waves_[i] = waves_[i + 1];
}

uint8_t Ripples::chooseColor(RandomSource &random) {
  latestColor_ = hasLatestColor_ ? drawDifferentColor(latestColor_, random)
                                 : random.below(RAINBOW_COLORS);
  hasLatestColor_ = true;
  return latestColor_;
}

void Ripples::addLight(const Wave &wave, uint32_t now,
                       Light (&lights)[KEY_COUNT]) const {
  const float front = frontAfter(now - wave.sentAt);
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const float behind = (front - wave.distances[key]) * (1 / WIDTH);
    if (behind < 0 || behind >= 1) continue;
    const float level = tailLevel(behind) * strengthAt(wave.distances[key]);
    lights[key].r += wave.color.r * level;
    lights[key].g += wave.color.g * level;
    lights[key].b += wave.color.b * level;
  }
}

void Ripples::draw(ModeContext &context) const {
  Light lights[KEY_COUNT] = {};
  for (uint8_t i = 0; i < count_; i++) addLight(waves_[i], context.now, lights);

  // All channels of a Key are scaled alike, so that its color does not shift.
  float levels[KEY_COUNT];
  float total = 0;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const Light &light = lights[key];
    const float strongest = fmaxf(light.r, fmaxf(light.g, light.b));
    levels[key] = strongest > 255 ? 255 / strongest : 1;
    total += (light.r + light.g + light.b) * levels[key];
  }

  const float gridLevel = total > MAXIMUM_LIGHT ? MAXIMUM_LIGHT / total : 1;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    const Light &light = lights[key];
    const float level = levels[key] * gridLevel;
    // Rounded down, so that the grid stays below its limit.
    context.frame.keys[key] = {static_cast<uint8_t>(light.r * level),
                               static_cast<uint8_t>(light.g * level),
                               static_cast<uint8_t>(light.b * level)};
  }
}
