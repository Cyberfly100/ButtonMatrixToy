#pragma once

#include <Toy.h>

// How the Settings look in the flash, and which of two copies counts. Free of
// hardware access; SettingsStorage.cpp reads and writes the copies.

// The copies are written in turn, each to its own erase block, so that one of
// them is always complete.
static const uint8_t SETTINGS_COPIES = 2;

// Takes four quad words, the smallest unit that can be written. They have to be
// written in order: the checksum is in the last one, so that a copy is only
// valid once it is complete.
struct SettingsCopy {
  static const uint8_t WORDS = 16;
  uint32_t words[WORDS];
};

// What the copies in the flash amount to.
struct StoredSettings {
  // Of the newest valid copy, or Toy::NO_MODE, Toy::NO_BRIGHTNESS, no Best
  // Scores and an empty Picture if there is none.
  Settings settings;
  // For the next copy. It replaces the one that is older or not valid.
  uint8_t nextPlace;
  uint32_t nextCounter;
};

// Takes any contents, such as those of blank or half-written flash. Copies are
// given in the order of their blocks. Each may be from firmware that did not
// save the Picture, which then is empty. The last one may also be from still
// earlier firmware, which used only that block, and then counts as older than
// any other.
StoredSettings findNewest(const SettingsCopy (&copies)[SETTINGS_COPIES]);

SettingsCopy makeCopy(const Settings &settings, uint32_t counter);
