#include "SettingsCopy.h"

// A copy has this marker, its counter, the Mode number, the level of
// Brightness, the Best Scores with four to a word, the lowest byte first, and
// the checksum.
static const uint32_t MARKER = 0x53636F72;
static const uint8_t SCORES_AT = 4;
static const uint8_t CHECKSUM_AT = SettingsCopy::WORDS - 1;
static_assert(SCORES_AT + Settings::BEST_SCORES / 4 == CHECKSUM_AT,
              "The Best Scores do not fit");

// Earlier firmware saved this marker, the Mode number in the lowest byte and
// the level of Brightness in the next, their complement and the marker again.
// The first versions saved only the Mode, which reads as no saved Brightness.
static const uint32_t EARLIER_MARKER = 0x4D6F6465;

// CRC-32 as in Ethernet, of everything before the checksum.
static uint32_t checksumOf(const SettingsCopy &copy) {
  uint32_t rest = UINT32_MAX;
  for (uint8_t i = 0; i < CHECKSUM_AT; i++) {
    rest ^= copy.words[i];
    for (uint8_t bit = 0; bit < 32; bit++) {
      rest = rest >> 1 ^ (rest & 1 ? 0xEDB88320 : 0);
    }
  }
  return ~rest;
}

static bool isValid(const SettingsCopy &copy) {
  return copy.words[0] == MARKER && copy.words[2] <= UINT8_MAX &&
         copy.words[3] <= UINT8_MAX &&
         copy.words[CHECKSUM_AT] == checksumOf(copy);
}

static bool isFromEarlierFirmware(const SettingsCopy &copy) {
  return copy.words[0] == EARLIER_MARKER && copy.words[2] == ~copy.words[1] &&
         copy.words[3] == EARLIER_MARKER && copy.words[1] <= UINT16_MAX;
}

// The counter wraps around, so only the difference tells. Valid copies are one
// apart.
static bool isNewer(const SettingsCopy &a, const SettingsCopy &b) {
  return static_cast<int32_t>(a.words[1] - b.words[1]) > 0;
}

static Settings settingsOf(const SettingsCopy &copy) {
  Settings settings = {static_cast<uint8_t>(copy.words[2]),
                       static_cast<uint8_t>(copy.words[3]),
                       {},
                       {}};
  for (uint8_t i = 0; i < Settings::BEST_SCORES; i++) {
    settings.bestScores[i] = copy.words[SCORES_AT + i / 4] >> i % 4 * 8;
  }
  return settings;
}

StoredSettings findNewest(const SettingsCopy (&copies)[SETTINGS_COPIES]) {
  const bool firstValid = isValid(copies[0]);
  const bool lastValid = isValid(copies[1]);
  if (firstValid || lastValid) {
    const bool lastCounts =
        lastValid && (!firstValid || isNewer(copies[1], copies[0]));
    const SettingsCopy &newest = copies[lastCounts ? 1 : 0];
    const uint8_t other = lastCounts ? 0 : 1;
    return {settingsOf(newest), other, newest.words[1] + 1};
  }
  // The first place, so that what earlier firmware saved in the last one stays
  // until the new copy is complete.
  StoredSettings stored = {{Toy::NO_MODE, Toy::NO_BRIGHTNESS, {}, {}}, 0, 0};
  if (isFromEarlierFirmware(copies[1])) {
    stored.settings.mode = copies[1].words[1];
    stored.settings.brightness = copies[1].words[1] >> 8;
  }
  return stored;
}

SettingsCopy makeCopy(const Settings &settings, uint32_t counter) {
  SettingsCopy copy = {
      {MARKER, counter, settings.mode, settings.brightness, 0, 0, 0, 0}};
  for (uint8_t i = 0; i < Settings::BEST_SCORES; i++) {
    copy.words[SCORES_AT + i / 4] |=
        static_cast<uint32_t>(settings.bestScores[i]) << i % 4 * 8;
  }
  copy.words[CHECKSUM_AT] = checksumOf(copy);
  return copy;
}
