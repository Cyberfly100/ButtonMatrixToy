#include "SettingsCopy.h"

// A copy has this marker, its counter, the Mode number, the level of
// Brightness, the Best Scores, room for more of them, the Picture and the
// checksum. Best Scores and Keys of the Picture take a byte each, with four to
// a word, the lowest byte first.
static const uint32_t MARKER = 0x50696374;
static const uint8_t SCORES_AT = 4;
// The room is for the Best Scores of 16 more Modes. It is written as 0, which
// means no Best Score, and ignored when read. So firmware with more Modes can
// use it without another marker.
static const uint8_t MORE_SCORES_AT = 7;
static const uint8_t PICTURE_AT = 11;
static const uint8_t CHECKSUM_AT = SettingsCopy::WORDS - 1;
static_assert(SCORES_AT + Settings::BEST_SCORES / 4 == MORE_SCORES_AT,
              "The Best Scores do not fit");
static_assert(PICTURE_AT + KEY_COUNT / 4 == CHECKSUM_AT,
              "The Picture does not fit");

// Firmware that did not save the Picture wrote this marker, the same up to the
// Best Scores, and then the checksum.
static const uint32_t MARKER_WITHOUT_PICTURE = 0x53636F72;
static const uint8_t CHECKSUM_WITHOUT_PICTURE_AT = 7;

// Still earlier firmware saved this marker, the Mode number in the lowest byte
// and the level of Brightness in the next, their complement and the marker
// again. The first versions saved only the Mode, which reads as no saved
// Brightness.
static const uint32_t EARLIER_MARKER = 0x4D6F6465;

// CRC-32 as in Ethernet, of everything before the checksum.
static uint32_t checksumOf(const SettingsCopy &copy, uint8_t checksumAt) {
  uint32_t rest = UINT32_MAX;
  for (uint8_t i = 0; i < checksumAt; i++) {
    rest ^= copy.words[i];
    for (uint8_t bit = 0; bit < 32; bit++) {
      rest = rest >> 1 ^ (rest & 1 ? 0xEDB88320 : 0);
    }
  }
  return ~rest;
}

static bool hasPicture(const SettingsCopy &copy) {
  return copy.words[0] == MARKER;
}

static bool isValid(const SettingsCopy &copy) {
  // Without this, the checksum of one format could make a copy of another or an
  // unknown one count.
  if (!hasPicture(copy) && copy.words[0] != MARKER_WITHOUT_PICTURE) {
    return false;
  }
  const uint8_t checksumAt =
      hasPicture(copy) ? CHECKSUM_AT : CHECKSUM_WITHOUT_PICTURE_AT;
  return copy.words[2] <= UINT8_MAX && copy.words[3] <= UINT8_MAX &&
         copy.words[checksumAt] == checksumOf(copy, checksumAt);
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

static uint8_t byteOf(const SettingsCopy &copy, uint8_t firstWord, uint8_t i) {
  return copy.words[firstWord + i / 4] >> i % 4 * 8;
}

// The byte must be 0 before.
static void setByte(SettingsCopy &copy, uint8_t firstWord, uint8_t i,
                    uint8_t value) {
  copy.words[firstWord + i / 4] |= static_cast<uint32_t>(value) << i % 4 * 8;
}

static Settings settingsOf(const SettingsCopy &copy) {
  Settings settings = {static_cast<uint8_t>(copy.words[2]),
                       static_cast<uint8_t>(copy.words[3]),
                       {},
                       {}};
  for (uint8_t i = 0; i < Settings::BEST_SCORES; i++) {
    settings.bestScores[i] = byteOf(copy, SCORES_AT, i);
  }
  if (hasPicture(copy)) {
    for (uint8_t key = 0; key < KEY_COUNT; key++) {
      settings.picture.keys[key] = byteOf(copy, PICTURE_AT, key);
    }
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
  SettingsCopy copy = {};
  copy.words[0] = MARKER;
  copy.words[1] = counter;
  copy.words[2] = settings.mode;
  copy.words[3] = settings.brightness;
  for (uint8_t i = 0; i < Settings::BEST_SCORES; i++) {
    setByte(copy, SCORES_AT, i, settings.bestScores[i]);
  }
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    setByte(copy, PICTURE_AT, key, settings.picture.keys[key]);
  }
  copy.words[CHECKSUM_AT] = checksumOf(copy, CHECKSUM_AT);
  return copy;
}
